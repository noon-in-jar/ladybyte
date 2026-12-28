"""Build the Android text stack from pinned, checksummed Meson wraps."""
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from urllib.request import urlopen
import zipfile

# Meson is a pure Python host tool. Obtain the exact official wheel without
# pip, a virtual environment, or changes to the host's Python installation.
MESON_VERSION = "1.10.1"
MESON_WHEEL_URL = "https://files.pythonhosted.org/packages/9c/d5/582789135863eec7c8c1fa31fbde401b3d5d82dbbb4a0973351a1698f738/meson-1.10.1-py3-none-any.whl"
MESON_WHEEL_SHA256 = "fe43d1cc2e6de146fbea78f3a062194bcc0e779efc8a0f0d7c35544dfb86731f"


def meson_command(base):
    cache = base.resolve() / "host-tools"
    destination = cache / f"meson-{MESON_VERSION}-{MESON_WHEEL_SHA256[:12]}"
    launcher = destination / "meson.py"
    if not launcher.is_file():
        cache.mkdir(parents=True, exist_ok=True)
        print(f"Downloading Meson {MESON_VERSION} for Android source builds", flush=True)
        with tempfile.TemporaryDirectory(prefix="meson-", dir=cache) as work:
            staging = Path(work) / "meson"
            try:
                with urlopen(MESON_WHEEL_URL, timeout=60) as response:
                    data = response.read()
            except OSError as error:
                raise ValueError(f"Unable to download Meson {MESON_VERSION}: {error}") from error
            if hashlib.sha256(data).hexdigest() != MESON_WHEEL_SHA256:
                raise ValueError(f"Meson {MESON_VERSION} download failed SHA-256 verification")
            wheel = Path(work) / "meson.whl"
            wheel.write_bytes(data)
            # The pinned wheel contains Python source, data files and its
            # Apache license. Extract it intact; Meson needs filesystem paths
            # for the scripts invoked later by Ninja.
            with zipfile.ZipFile(wheel) as archive:
                archive.extractall(staging)
            (staging / "meson.py").write_text(
                "from mesonbuild.mesonmain import main\n"
                "if __name__ == '__main__':\n"
                "    raise SystemExit(main())\n", encoding="utf-8")
            try:
                staging.rename(destination)
            except OSError:
                # A concurrent build may have published the same verified
                # tool while we downloaded it. Never replace that directory.
                if not launcher.is_file():
                    raise
    return [sys.executable, str(launcher)]


TARGETS = {
    "armeabi-v7a": ("armv7a-linux-androideabi", "arm", "armv7a"),
    "arm64-v8a": ("aarch64-linux-android", "aarch64", "aarch64"),
    "x86_64": ("x86_64-linux-android", "x86_64", "x86_64"),
}

OPTIONS = (
    "--buildtype", "release", "--libdir", "lib", "--default-library", "static",
    "-Db_staticpic=true", "-Dauto_features=disabled", "--wrap-mode=default",
    "--force-fallback-for=pango,glib,harfbuzz,freetype2,cairo,fontconfig,fribidi,pixman,libffi,pcre2,zlib,libpng,expat,proxy-libintl,bzip2",
    "-Dpango:introspection=disabled", "-Dpango:fontconfig=enabled",
    "-Dpango:freetype=enabled", "-Dpango:cairo=enabled",
    "-Dglib:tests=false", "-Dglib:introspection=disabled",
    "-Dglib:libmount=disabled", "-Dglib:selinux=disabled", "-Dglib:nls=disabled",
    "-Dharfbuzz:freetype=enabled", "-Dharfbuzz:tests=disabled", "-Dharfbuzz:utilities=disabled",
    "-Dcairo:freetype=enabled", "-Dcairo:fontconfig=enabled", "-Dcairo:png=enabled", "-Dcairo:tests=disabled",
    "-Dfontconfig:tests=disabled", "-Dlibffi:tests=false", "-Dfribidi:tests=false",
    "-Dfribidi:bin=false", "-Dfribidi:docs=false", "-Dlibpng:tests=false",
    "-Dpango:build-testsuite=false", "-Dpango:build-examples=false",
)


def quote(value):
    return "'" + str(value).replace("\\", "\\\\").replace("'", "\\'") + "'"


def cross_file(ndk, abi, api, prefix, pkgconfig):
    host = {"linux": "linux-x86_64", "darwin": "darwin-x86_64", "win32": "windows-x86_64"}[sys.platform]
    binary = ndk / "toolchains/llvm/prebuilt" / host / "bin"
    extension = ".exe" if os.name == "nt" else ""
    target, family, cpu = TARGETS[abi]
    def executable(tool):
        path = binary / (tool + extension)
        if not path.is_file():
            raise ValueError(f"Missing NDK compiler tool: {path}")
        return quote(path.as_posix())
    return f"""[binaries]
c = [{executable('clang')}, '--target={target}{api}']
cpp = [{executable('clang++')}, '--target={target}{api}']
ar = {executable('llvm-ar')}
strip = {executable('llvm-strip')}
pkg-config = {quote(Path(pkgconfig).as_posix())}
[properties]
needs_exe_wrapper = true
pkg_config_libdir = {quote((prefix / 'lib/pkgconfig').as_posix())}
[host_machine]
system = 'android'
cpu_family = '{family}'
cpu = '{cpu}'
endian = 'little'
[built-in options]
c_args = ['-fPIC']
cpp_args = ['-fPIC']
"""


def source_dependencies(base, ndk, abis, api):
    recipe = Path(__file__).resolve().parent / "android_text"
    digest = hashlib.sha256(Path(__file__).read_bytes())
    for file in sorted(recipe.rglob("*")):
        if file.is_file():
            digest.update(file.relative_to(recipe).as_posix().encode())
            digest.update(file.read_bytes())
    digest.update((ndk / "source.properties").read_bytes())
    digest.update(str(api).encode())
    root = base / ("text-" + digest.hexdigest()[:16])
    source = root / "source"
    if not source.exists():
        shutil.copytree(recipe, source)
    command = None
    pkgconfig = None
    for abi in abis:
        prefix = root / abi
        marker = prefix / ".ladybyte-text-ready"
        required = ("pangocairo.pc", "pangoft2.pc", "harfbuzz.pc", "freetype2.pc", "fontconfig.pc")
        if marker.is_file() and all((prefix / "lib/pkgconfig" / name).is_file() for name in required):
            continue
        if command is None:
            pkgconfig = shutil.which("pkg-config") or shutil.which("pkgconf")
            if not pkgconfig or not shutil.which("gperf") or not shutil.which("ninja"):
                raise ValueError("Android source dependencies require host pkg-config, gperf and Ninja on PATH")
            command = meson_command(base)
        cross = root / (abi + ".ini")
        cross.write_text(cross_file(ndk, abi, api, prefix, pkgconfig), encoding="utf-8")
        build = root / ("build-" + abi)
        flags = ["--reconfigure"] if (build / "meson-private/coredata.dat").is_file() else []
        # Meson cross configuration uses only the target prefix. Native build
        # utilities (gperf, Python, compiler for generated tables) run on the host.
        env = dict(os.environ, PKG_CONFIG_PATH="", PKG_CONFIG_LIBDIR=str(prefix / "lib/pkgconfig"),
                   PKG_CONFIG_SYSROOT_DIR="")
        print(f"Building Android text dependencies for {abi}", flush=True)
        subprocess.run([*command, "setup", *flags, build, source,
                        "--cross-file", cross, "--prefix", prefix, *OPTIONS],
                       check=True, env=env)
        jobs = int(os.getenv("LADYBYTE_ANDROID_JOBS", str(min(4, os.cpu_count() or 1))))
        if jobs < 1:
            raise ValueError("LADYBYTE_ANDROID_JOBS must be positive")
        subprocess.run([*command, "compile", "-C", build, "-j", str(jobs)], check=True, env=env)
        subprocess.run([*command, "install", "-C", build, "--no-rebuild"], check=True, env=env)
        if not all((prefix / "lib/pkgconfig" / name).is_file() for name in required):
            raise ValueError(f"Android text stack did not install all required metadata: {prefix}")
        marker.touch()
    return root
