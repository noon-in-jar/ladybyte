"""Private host build tools for the Android source SDK (never target libraries)."""
import hashlib
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys
import tempfile
from urllib.request import urlopen
import zipfile

NINJA_VERSION = "1.13.1"
NINJA_RELEASE = f"https://github.com/ninja-build/ninja/releases/download/v{NINJA_VERSION}/"
NINJA_PACKAGES = {
    ("darwin", "x86_64"): ("ninja-mac.zip", "da7797794153629aca5570ef7c813342d0be214ba84632af886856e8f0063dd9"),
    ("darwin", "arm64"): ("ninja-mac.zip", "da7797794153629aca5570ef7c813342d0be214ba84632af886856e8f0063dd9"),
    ("linux", "x86_64"): ("ninja-linux.zip", "0830252db77884957a1a4b87b05a1e2d9b5f658b8367f82999a941884cbe0238"),
    ("linux", "arm64"): ("ninja-linux-aarch64.zip", "740f1b9f9d8ae68438240a6a2f3f7a27fc8b1946d2024a6a6b25857ee877987b"),
    ("win32", "x86_64"): ("ninja-win.zip", "26a40fa8595694dec2fad4911e62d29e10525d2133c9a4230b66397774ae25bf"),
    ("win32", "arm64"): ("ninja-winarm64.zip", "fb959b674970e36a7c9a23191524b80fb5298fc71fc98bfa42456bcc0a8dfb2f"),
}
NINJA_LICENSE = (
    "https://raw.githubusercontent.com/ninja-build/ninja/v1.13.1/COPYING",
    "eb7e9ab9690124c5c9f42bdc81383d886a3dede26345b6ed15bbad7caf81f7ea",
)
PKGCONF_SOURCE = (
    "https://distfiles.ariadne.space/pkgconf/pkgconf-2.5.1.tar.xz",
    "cd05c9589b9f86ecf044c10a2269822bc9eb001eced2582cfffd658b0a50c243",
)
PKGCONF_LICENSE = (
    "https://raw.githubusercontent.com/pkgconf/pkgconf/pkgconf-2.5.1/COPYING",
    "07ee94b50a41ee3fc4e13a9b9c60b26fc28488494c465639f7e5f07a3952ec04",
)
GPERF_SOURCE = (
    "https://ftp.gnu.org/gnu/gperf/gperf-3.3.tar.gz",
    "fd87e0aba7e43ae054837afd6cd4db03a3f2693deb3619085e6ed9d8d9604ad8",
)
# These are native Windows host executables and their runtime DLLs, obtained
# directly from MSYS2's official package repository; no MSYS2 installation.
# The Android binaries/libraries remain source-built for each NDK ABI.
WINDOWS_REPO = "https://repo.msys2.org/mingw/ucrt64/"
WINDOWS_PKGCONF = (
    "mingw-w64-ucrt-x86_64-pkgconf-1~2.5.1-2-any.pkg.tar.zst",
    "8b99a0fb51d13cb9d86cefcd1b130142b9a198a86e9786cd56ab59e452e0e4ba",
)
WINDOWS_GPERF = (
    ("mingw-w64-ucrt-x86_64-gperf-3.3-1-any.pkg.tar.zst",
     "d502483b5b0229546d245022be86a10af922aabdbdd5b1eae64f2fbcf4101c91",
     ("gperf.exe",)),
    ("mingw-w64-ucrt-x86_64-gcc-libs-15.2.0-14-any.pkg.tar.zst",
     "0d5492221473ff2456941572a6c03358798161e7ddc8239850a3922027253ef4",
     ("libgcc_s_seh-1.dll", "libstdc++-6.dll")),
    ("mingw-w64-ucrt-x86_64-libwinpthread-14.0.0.r777.g38da246f8-2-any.pkg.tar.zst",
     "521ff237e112e56378d0a29457e88dabdccc1d8d1718d26cd813ab22e25ea875",
     ("libwinpthread-1.dll",)),
)


def host_machine():
    machine = platform.machine().lower()
    return sys.platform, {"amd64": "x86_64", "aarch64": "arm64"}.get(machine, machine)


def download(url, checksum, dest):
    # curl uses the operating system's trust store on macOS and Windows.
    # Python's HTTPS client is the fallback when curl is not present.
    curl = shutil.which("curl")
    try:
        if curl:
            subprocess.run([curl, "--fail", "--location", "--silent", "--show-error",
                            "--max-time", "120", "--output", dest, url], check=True)
        else:
            with urlopen(url, timeout=90) as response, dest.open("wb") as file:
                shutil.copyfileobj(response, file)
    except (OSError, subprocess.CalledProcessError) as error:
        raise ValueError(f"Unable to download Android host tool {url}: {error}") from error
    with dest.open("rb") as file:
        actual = hashlib.file_digest(file, "sha256").hexdigest()
    if actual != checksum:
        raise ValueError(f"Android host tool SHA-256 verification failed: {url}")
    return dest


def extract_tar(url, checksum, work, env):
    # CMake is already required, and supports tar.gz, tar.xz and tar.zst.
    name = url.rsplit("/", 1)[-1]
    archive = download(url, checksum, work / name)
    folder = work / (name + "-source")
    folder.mkdir()
    subprocess.run(["cmake", "-E", "tar", "xf", archive], cwd=folder, env=env, check=True)
    return folder


def ensure_tool(cache, key, executable, builder, env):
    destination = cache / key
    path = destination / executable
    if path.is_file():
        return path
    cache.mkdir(parents=True, exist_ok=True)
    print(f"Preparing Android host tool {key}", flush=True)
    with tempfile.TemporaryDirectory(prefix="tool-", dir=cache) as temp:
        work = Path(temp)
        staging = work / "ready"
        staging.mkdir()
        builder(work, staging)
        subprocess.run([staging / executable, "--version"], env=env, check=True)
        try:
            staging.rename(destination)
        except OSError:
            if not path.is_file():
                raise
    return path


def ninja_tool(cache, env, host):
    package = NINJA_PACKAGES.get(host)
    if package is None:
        raise ValueError(f"No bundled Ninja for {host}; use a native Ninja executable")
    name, checksum = package
    executable = "ninja.exe" if host[0] == "win32" else "ninja"

    def build(work, staging):
        archive = download(NINJA_RELEASE + name, checksum, work / name)
        with zipfile.ZipFile(archive) as z:
            binary = staging / executable
            binary.write_bytes(z.read(executable))
        binary.chmod(0o755)
        download(*NINJA_LICENSE, staging / "LICENSE-Ninja.txt")

    return ensure_tool(cache, f"ninja-{NINJA_VERSION}-{host[0]}-{host[1]}", executable, build, env)


def copy_windows_package(work, staging, env, name, checksum, files):
    folder = extract_tar(WINDOWS_REPO + name, checksum, work, env) / "ucrt64"
    for filename in files:
        shutil.copy2(folder / "bin" / filename, staging / filename)
    licenses = folder / "share/licenses"
    if licenses.is_dir():
        shutil.copytree(licenses, staging / "licenses", dirs_exist_ok=True)


def pkgconf_tool(base, cache, env, host):
    if host[0] == "win32":
        def build(work, staging):
            copy_windows_package(work, staging, env, *WINDOWS_PKGCONF,
                                 ("pkg-config.exe", "pkgconf.exe", "libpkgconf-7.dll"))
            download(*PKGCONF_LICENSE, staging / "LICENSE-pkgconf.txt")

        return ensure_tool(cache, "pkgconf-2.5.1-windows-x64", "pkg-config.exe", build, env)

    def build(work, staging):
        from android_deps import meson_command
        source = extract_tar(*PKGCONF_SOURCE, work, env) / "pkgconf-2.5.1"
        meson = meson_command(base)
        output = work / "build"
        subprocess.run([*meson, "setup", output, source, "--buildtype", "release",
                        "--default-library", "static", "-Dtests=disabled"], env=env, check=True)
        subprocess.run([*meson, "compile", "-C", output, "-j", "4", "pkgconf:executable"], env=env, check=True)
        shutil.copy2(output / "pkgconf", staging / "pkgconf")
        shutil.copy2(output / "pkgconf", staging / "pkg-config")
        shutil.copy2(source / "COPYING", staging / "LICENSE-pkgconf.txt")

    return ensure_tool(cache, f"pkgconf-2.5.1-{host[0]}-{host[1]}", "pkg-config", build, env)


def gperf_tool(cache, env, host):
    if host[0] == "win32":
        def build(work, staging):
            for name, checksum, files in WINDOWS_GPERF:
                copy_windows_package(work, staging, env, name, checksum, files)

        return ensure_tool(cache, "gperf-3.3-windows-x64", "gperf.exe", build, env)

    def build(work, staging):
        make = shutil.which("make", path=env["PATH"])
        if not make:
            raise ValueError("Building GNU gperf requires the host compiler's make utility")
        source = extract_tar(*GPERF_SOURCE, work, env) / "gperf-3.3"
        # A fresh one-shot tool build does not need generated dependency
        # tracking. Invoke make by name so recursive make handles spaces in PATH.
        build_env = dict(env, MAKE="make", MKDIR_P="mkdir -p", INSTALL="install -c")
        subprocess.run([source / "configure", "--disable-dependency-tracking"],
                       cwd=source, env=build_env, check=True)
        subprocess.run(["make", "-j4"], cwd=source, env=build_env, check=True)
        shutil.copy2(source / "src/gperf", staging / "gperf")
        shutil.copy2(source / "COPYING", staging / "LICENSE-gperf.txt")

    return ensure_tool(cache, f"gperf-3.3-{host[0]}-{host[1]}", "gperf", build, env)


def host_tools(base, require_gperf=True, environment=None):
    """Reuse PATH tools, otherwise provision them and return a child-only PATH."""
    base = base.resolve()
    cache = base / "host-tools"
    host = host_machine()
    env = dict(os.environ if environment is None else environment)
    env.setdefault("PATH", os.defpath)

    def find(names, provision):
        for name in names:
            found = shutil.which(name, path=env["PATH"])
            if found:
                return Path(found).absolute()
        path = provision()
        env["PATH"] = str(path.parent) + os.pathsep + env["PATH"]
        return path

    ninja = find(("ninja",), lambda: ninja_tool(cache, env, host))
    env["NINJA"] = str(ninja)
    pkgconfig = find(("pkg-config", "pkgconf"), lambda: pkgconf_tool(base, cache, env, host))
    if require_gperf:
        find(("gperf",), lambda: gperf_tool(cache, env, host))
    return ninja, pkgconfig, env
