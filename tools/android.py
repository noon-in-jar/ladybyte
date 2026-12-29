"""Build the shared native UI with the Android NDK, then package it with Gradle."""
import hashlib
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile

ABIS = ("armeabi-v7a", "arm64-v8a", "x86_64")
ELF = {"armeabi-v7a": (1, 40), "arm64-v8a": (2, 183), "x86_64": (2, 62)}
LIBRARIES = ("libmain.so", "libSDL3.so", "libc++_shared.so")
SDL_TAG = "release-3.2.0"
# Keep these pins in sync with cmake/{Libuv,Zstd}Dependency.cmake.
NATIVE_SOURCES = (
    ("libuv", "https://github.com/libuv/libuv.git", "v1.51.0",
     "5152db2cbfeb5582e9c27c5ea1dba2cd9e10759b", "CMakeLists.txt"),
    ("zstd", "https://github.com/facebook/zstd.git", "v1.5.7",
     "f8745da6ff1ad1e7bab384bd1f9d742439278e99", "build/cmake/CMakeLists.txt"),
)
MIN_API = 28
MIN_COMPILE_API = 35
MIN_NDK_MAJOR = 30

# Official SHA-256 values: https://gradle.org/release-checksums/
# The wrapper bootstrap is Gradle 9.6.0; it can launch pinned distributions.
WRAPPER_SHA256 = "497c8c2a7e5031f6aa847f88104aa80a93532ec32ee17bdb8d1d2f67a194a9c7"
GRADLE_CHECKSUMS = {
    "8.9": "d725d707bfabd4dfdc958c624003b3c80accc03f7037b5122c4b1d0ef15cecab",
    "8.11.1": "f397b287023acdba1e9f6fc5ea72d22dd63669d59ed4a289a29b1a76eee151c6",
    "8.13": "20f1b1176237254a6fc204d8434196fa11a4cfb387567519c61556e8710aed78",
    "8.14.9": "a74b0d619ee5e00f660528209c00d653b176ff2bdd98f449573c5817c74cb8ff",
    "9.3.1": "b266d5ff6b90eada6dc3b20cb090e3731302e553a27c5d3e4df1f0d76beaff06",
    "9.5.0": "553c78f50dafcd54d65b9a444649057857469edf836431389695608536d6b746",
    "9.6.0": "bbaeb2fef8710818cf0e261201dab964c572f92b942812df0c3620d62a529a01",
    "9.9.4": "b2e9488498a2495d12f499d55c9a16fc48b1961ef051d384e13276e333de9f9b",
}


def selected_abis(values):
    result = values or list(ABIS)
    if len(set(result)) != len(result) or any(x not in ABIS for x in result):
        raise ValueError(f"Choose unique Android ABIs: {', '.join(ABIS)}")
    return result


def verify_elf(data, abi, name):
    if (len(data) < 20 or data[:4] != b"\x7fELF" or data[5] != 1
            or struct.unpack_from("<H", data, 16)[0] != 3
            or (data[4], struct.unpack_from("<H", data, 18)[0]) != ELF[abi]):
        raise ValueError(f"{name} is not an Android {abi} ELF library")


def verify_load_alignment(data, abi, name):
    verify_elf(data, abi, name)
    # Android 15 devices with 16 KiB pages require aligned 64-bit load segments.
    if ELF[abi][0] != 2:
        return
    if len(data) < 64:
        raise ValueError(f"{name} has a truncated ELF header")
    offset = struct.unpack_from("<Q", data, 32)[0]
    size, count = struct.unpack_from("<HH", data, 54)
    if size < 56 or not count or offset + size * count > len(data):
        raise ValueError(f"{name} has an invalid ELF program header table")
    loads = 0
    for i in range(count):
        pos = offset + size * i
        if struct.unpack_from("<I", data, pos)[0] == 1:  # PT_LOAD
            loads += 1
            if struct.unpack_from("<Q", data, pos + 48)[0] < 16384:
                raise ValueError(f"{name} has a load segment below 16 KiB alignment")
    if not loads:
        raise ValueError(f"{name} has no ELF load segments")


def verify_android_entry(library, ndk, env):
    """SDLActivity resolves SDL_main by name, not merely an ELF main symbol."""
    host = {"linux": "linux-x86_64", "darwin": "darwin-x86_64", "win32": "windows-x86_64"}[sys.platform]
    suffix = ".exe" if os.name == "nt" else ""
    nm = ndk / "toolchains/llvm/prebuilt" / host / "bin" / ("llvm-nm" + suffix)
    if not nm.is_file():
        raise ValueError(f"Missing NDK symbol tool: {nm}")
    result = subprocess.run([nm, "--dynamic", "--defined-only", "--extern-only",
                             "--format=posix", library], env=env, check=True,
                            capture_output=True, text=True)
    if not any(line.split()[:2] == ["SDL_main", "T"] for line in result.stdout.splitlines()):
        raise ValueError(f"{library} does not export SDL_main; use ladybyte_configure_project "
                         "with a valid Android application.entry")


def verify_apk(apk, abis):
    with zipfile.ZipFile(apk) as archive:
        paths = set(archive.namelist())
        if "AndroidManifest.xml" not in paths or "assets/resources/resources.lbc" not in paths:
            raise ValueError("APK is missing its manifest or resource catalog")
        expected = {f"lib/{abi}/{name}" for abi in abis for name in LIBRARIES}
        actual = {name for name in paths if name.startswith("lib/") and name.endswith(".so")}
        if actual != expected:
            raise ValueError(f"Unexpected APK native libraries: missing {expected - actual}, extra {actual - expected}")
        for abi in abis:
            for name in LIBRARIES:
                entry = f"lib/{abi}/{name}"
                verify_load_alignment(archive.read(entry), abi, entry)


def checked_tool(name, override, sdk):
    path = os.getenv(override)
    if not path and sdk:
        candidate = sdk.parents[2] / "bin" / (name + (".exe" if os.name == "nt" else ""))
        if candidate.is_file():
            path = str(candidate)
    path = path or shutil.which(name)
    if not path or not Path(path).is_file():
        raise ValueError(f"Set {override} to the native {name} executable")
    return Path(path).resolve()


def package_revision(path):
    """Read the actual installed revision, not the directory's spelling."""
    props = path / "source.properties"
    if props.is_file():
        try:
            revision = re.search(r"^Pkg.Revision\s*=\s*(\d+(?:\.\d+)*)(?:\s*(?:-?rc|beta)\s*\d+)?\s*$",
                                 props.read_text(encoding="utf-8"), re.M | re.I)
        except (OSError, UnicodeError):
            return None
        if revision:
            return tuple(map(int, revision.group(1).split(".")))
    return None


def api_name(api):
    major, minor = api
    return f"{major}.{minor}" if minor else str(major)


def sdk_platforms(sdk):
    # Modern SDK Manager installs e.g. android-37.0, not android-37.
    # Compare numeric major/minor components, not directory names or floats.
    result = []
    for path in (sdk / "platforms").glob("android-*"):
        match = re.fullmatch(r"android-(\d+)(?:\.(\d+))?", path.name)
        if match and (path / "android.jar").is_file():
            result.append((int(match[1]), int(match[2] or 0)))
    return result


def discover_sdk():
    candidates = []
    for variable in ("ANDROID_HOME", "ANDROID_SDK_ROOT"):
        if value := os.getenv(variable):
            candidates.append(Path(value).expanduser())
    if sys.platform == "darwin":
        candidates.append(Path.home() / "Library/Android/sdk")
    elif sys.platform == "win32":
        candidates.append(Path(os.getenv("LOCALAPPDATA") or Path.home() / "AppData/Local") / "Android/Sdk")
    else:
        candidates.extend((Path.home() / "Android/Sdk", Path.home() / "Android/sdk"))
    # Recognize existing command-line tools when installed outside the defaults.
    for name in ("adb", "sdkmanager"):
        if executable := shutil.which(name):
            for path in Path(executable).resolve().parents:
                if (path / "platforms").is_dir():
                    candidates.append(path)
                    break
    checked = {}
    for path in candidates:
        sdk = path.resolve()
        if sdk in checked:
            continue
        platforms = sdk_platforms(sdk)
        if platforms and (api := max(platforms))[0] >= MIN_COMPILE_API:
            return sdk, api
        names = sorted(p.name for p in (sdk / "platforms").glob("android-*"))
        checked[sdk] = ", ".join(names) or "no platforms"
    locations = "; ".join(f"{path} ({names})" for path, names in checked.items())
    raise ValueError(f"No Android SDK with a complete API {MIN_COMPILE_API} or newer platform found. "
                     f"Checked: {locations or 'no SDK paths'}. Set ANDROID_HOME to the SDK root.")


def toolchain():
    sdk, api = discover_sdk()
    explicit = os.getenv("ANDROID_NDK_HOME")
    def revision(path):
        if not (path / "build/cmake/android.toolchain.cmake").is_file():
            return None
        version = package_revision(path)
        return version if version and version[0] >= MIN_NDK_MAJOR else None
    if explicit:
        ndk = Path(explicit).resolve()
        if not revision(ndk):
            raise ValueError(f"ANDROID_NDK_HOME must point to an installed NDK r{MIN_NDK_MAJOR} or newer")
    else:
        candidates = [(v, p) for p in (sdk / "ndk").glob("*") if (v := revision(p))]
        ndk = max(candidates, key=lambda pair: pair[0], default=(None, None))[1]
        if ndk is None:
            raise ValueError(f"Install Android NDK r{MIN_NDK_MAJOR} or newer or set ANDROID_NDK_HOME")
    return sdk, ndk.resolve(), api


def sdk_gradle_plugin(api):
    """Select a pinned Gradle distribution compatible with the detected SDK.
    https://developer.android.com/build/releases/about-agp
    A global Gradle installation is never consulted.
    """
    major, minor = api
    if api >= (37, 2):
        return "9.4.0", "9.6.0", (36, 0, 0)
    if api >= (37, 1):
        return "9.3.1", "9.5.0", (36, 0, 0)
    if major >= 37:
        return "9.1.1", "9.3.1", (36, 0, 0)
    if minor:
        return "8.13.0", "8.13", (35, 0, 0)
    if major >= 36:
        return "8.9.1", "8.11.1", (35, 0, 0)
    return "8.7.3", "8.9", (35, 0, 0)


def gradle_plugin(api, java_major=17):
    """Choose for both the compile SDK and the actual Gradle runtime JDK.

    https://docs.gradle.org/current/userguide/compatibility.html
    Keep the SDK's AGP unless moving from Gradle 8 to 9 requires AGP 9.
    """
    if not 17 <= java_major <= 27:
        raise ValueError(f"Java {java_major} is not supported by the Android Gradle toolchain; "
                         "use JDK 17–27")
    agp, gradle, minimum = sdk_gradle_plugin(api)
    if java_major >= 25 and gradle.startswith("8."):
        agp, gradle, minimum = "9.1.1", "9.3.1", (36, 0, 0)
    # JDK 26+ jlink requires build signatures in java.base. AGP 9.2
    # fixed the Android JDK-image transform (Google issue 486844145).
    # Gradle's JVM compatibility alone cannot fix this Android-specific step.
    if java_major >= 26 and tuple(map(int, agp.split("."))) < (9, 2, 1):
        agp, minimum = "9.2.1", (36, 0, 0)
    # Pinned releases meeting the documented minimum JVM versions. In
    # particular, Java 27 requires Gradle 9.8 or later.
    required = ("9.9.4" if java_major >= 27 else
                "9.5.0" if java_major >= 26 else
                "9.3.1" if java_major >= 25 else
                "8.14.9" if java_major >= 24 else
                "8.13" if java_major >= 23 else
                "8.9")
    def version_tuple(value):
        return tuple(map(int, value.split(".")))
    if version_tuple(gradle) < version_tuple(required):
        gradle = required
    return agp, gradle, minimum


def wrapper_properties(version):
    checksum = GRADLE_CHECKSUMS[version]
    return ("distributionBase=GRADLE_USER_HOME\n"
            "distributionPath=wrapper/dists\n"
            f"distributionUrl=https\\://services.gradle.org/distributions/gradle-{version}-bin.zip\n"
            f"distributionSha256Sum={checksum}\n"
            "networkTimeout=120000\n"
            "validateDistributionUrl=true\n"
            "zipStoreBase=GRADLE_USER_HOME\n"
            "zipStorePath=wrapper/dists\n")


def java_executable():
    suffix = ".exe" if os.name == "nt" else ""
    if home := os.getenv("JAVA_HOME"):
        java = Path(home) / "bin" / ("java" + suffix)
        javac = Path(home) / "bin" / ("javac" + suffix)
    else:
        java = shutil.which("java")
        javac = shutil.which("javac")
    if not java or not javac or not Path(java).is_file() or not Path(javac).is_file():
        raise ValueError("Install JDK 17+ and set JAVA_HOME or put java and javac on PATH")
    return Path(java).absolute()


def java_runtime_major(java):
    # JDKs publish their version in the release file. Resolve symlinks so
    # PATH installations work; on macOS /usr/bin/java is a launcher, so
    # fall back to asking the selected JVM itself.
    release = Path(java).resolve().parent.parent / "release"
    if release.is_file():
        match = re.search(r'^JAVA_VERSION="(?:1\.)?(\d+)(?:[.\-+][^"]*)?"$', release.read_text(), re.M)
        if match:
            return int(match.group(1))
    try:
        result = subprocess.run([java, "-XshowSettings:properties", "-version"],
                                check=True, capture_output=True, text=True, timeout=30)
    except (OSError, subprocess.SubprocessError) as error:
        raise ValueError(f"Unable to determine Java version from {java}: {error}") from error
    match = re.search(r"^\s*java\.specification\.version\s*=\s*(?:1\.)?(\d+)\s*$",
                      result.stdout + "\n" + result.stderr, re.M)
    if not match:
        raise ValueError(f"Unable to determine Java version from {java}")
    return int(match.group(1))


def wrapper_command(java, stage, *args):
    jar = stage / "gradle/wrapper/gradle-wrapper.jar"
    if not jar.is_file() or hashlib.sha256(jar.read_bytes()).hexdigest() != WRAPPER_SHA256:
        raise ValueError("Missing or invalid bundled Gradle Wrapper; reinstall Ladybyte SDK")
    # Invoke the same Java bootstrap as gradlew/gradlew.bat, without
    # shell-dependent quoting of arbitrary project paths on Windows.
    return [java, "-Dfile.encoding=UTF-8", "-Dorg.gradle.appname=gradlew",
            "-jar", jar, *args]


def compile_sdk_declaration(api):
    major, minor = api
    # Android 17 documentation uses compileSdk = 37 for platform android-37.0.
    # Nonzero minor versions need the expanded AGP 8.13+ DSL.
    if not minor:
        return f"compileSdk = {major}"
    return f"compileSdk {{ version = release({major}) {{ minorApiLevel = {minor} }} }}"


def installed_build_tools(sdk, minimum):
    candidates = []
    executable = "zipalign.exe" if os.name == "nt" else "zipalign"
    for path in (sdk / "build-tools").glob("*"):
        if not re.fullmatch(r"\d+\.\d+\.\d+", path.name):
            continue
        version = tuple(map(int, path.name.split(".")))
        if version >= minimum and package_revision(path) == version and (path / executable).is_file():
            candidates.append((version, path))
    selected = max(candidates, key=lambda pair: pair[0], default=None)
    if not selected:
        raise ValueError("Install Android SDK build-tools " + ".".join(map(str, minimum)) + " or newer")
    return selected[1]


def packaging_tools(sdk, api, java_major=17):
    agp, gradle, minimum = gradle_plugin(api, java_major)
    return agp, gradle, installed_build_tools(sdk, minimum)


def sdl_source(build):
    explicit = os.getenv("LADYBYTE_ANDROID_SDL_SOURCE")
    source = Path(explicit).resolve() if explicit else build / "SDL3"
    if not source.exists() and not explicit:
        source.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(["git", "clone", "--depth", "1", "--branch", SDL_TAG,
                        "https://github.com/libsdl-org/SDL.git", source], check=True)
    header = source / "include/SDL3/SDL_version.h"
    java = source / "android-project/app/src/main/java/org/libsdl/app/SDLActivity.java"
    if not header.is_file() or not java.is_file():
        raise ValueError("Set LADYBYTE_ANDROID_SDL_SOURCE to the SDL 3.2.0 source checkout")
    text = header.read_text()
    for part, value in (("MAJOR", 3), ("MINOR", 2), ("MICRO", 0)):
        if not re.search(rf"^#define SDL_{part}_VERSION\s+{value}\s*$", text, re.M):
            raise ValueError("Android SDL Java and C++ sources must both be release-3.2.0")
    return source


def native_sources(base, env):
    """Fetch once per project; each ABI builds in its own CMake binary tree."""
    base.mkdir(parents=True, exist_ok=True)
    sources = {}
    for name, url, tag, revision, marker in NATIVE_SOURCES:
        source = base / f"{name}-{tag}"

        def validate(path):
            if not (path / marker).is_file() or not (path / ".git").is_dir():
                raise ValueError(f"Incomplete Android source checkout: {path}")
            result = subprocess.run(["git", "-C", path, "rev-parse", "HEAD"],
                                    env=env, check=True, capture_output=True, text=True)
            if result.stdout.strip() != revision:
                raise ValueError(f"Android {name} source revision mismatch: {path}")

        if not source.exists():
            print(f"Downloading Android {name} {tag} source (shared across ABIs)", flush=True)
            # Do not expose a half-cloned tree after interruption/network failure.
            with tempfile.TemporaryDirectory(prefix=f".{name}-", dir=base) as work:
                staging = Path(work) / "source"
                subprocess.run(["git", "clone", "--depth", "1", "--branch", tag, url, staging],
                               env=env, check=True)
                validate(staging)
                try:
                    staging.rename(source)
                except OSError:
                    # Another build may have published the same pinned checkout.
                    if not source.is_dir():
                        raise
        validate(source)
        sources[name] = source.resolve()
    return sources


def lbx_functions(compiler):
    source = os.getenv("LADYBYTE_LBX_SOURCE_DIR")
    candidates = [compiler.parent.parent / "lib/cmake/LBX/LBXFunctions.cmake",
                  compiler.parent.parent / "lib64/cmake/LBX/LBXFunctions.cmake"]
    if source:
        candidates.insert(0, Path(source) / "cmake/LBXFunctions.cmake")
    helper = next((p for p in candidates if p.is_file()), None)
    if not helper:
        raise ValueError("Install host LBX or set LADYBYTE_LBX_SOURCE_DIR (LBXFunctions.cmake missing)")
    return helper.resolve()


def stage_android_project(template, stage, identifier, target, version, compile_sdk, agp, build_tools, gradle, splash=None, icons=None):
    for name in ("settings.gradle.kts", "build.gradle.kts", "src/main/AndroidManifest.xml"):
        path = stage / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text((template / name).read_text().replace("@ID@", identifier)
                        .replace("@NAME@", target).replace("@VERSION@", version)
                        .replace("@COMPILE_SDK@", compile_sdk_declaration(compile_sdk)).replace("@AGP@", agp)
                        .replace("@BUILD_TOOLS@", build_tools), encoding="utf-8")
    shutil.copytree(template / "src/main/java", stage / "src/main/java")
    for script in ("gradlew", "gradlew.bat"):
        shutil.copy2(template / script, stage / script)
    if os.name != "nt":
        (stage / "gradlew").chmod(0o755)
    shutil.copytree(template / "gradle", stage / "gradle")
    (stage / "gradle/wrapper/gradle-wrapper.properties").write_text(
        wrapper_properties(gradle), encoding="utf-8")
    if splash:
        from splash import android_resources
        android_resources(stage, splash)
    if icons and (icons.get("android") or icons.get("image")):
        manifest = stage / "src/main/AndroidManifest.xml"
        text = manifest.read_text(encoding="utf-8").replace(
            'android:allowBackup="false"', 'android:allowBackup="false" android:icon="@mipmap/ic_launcher" android:roundIcon="@mipmap/ic_launcher"')
        manifest.write_text(text, encoding="utf-8")
        if icons.get("android"):
            source = Path(icons["android"])
            destination = stage / "src/main/res"
            for folder in source.iterdir():
                if folder.is_dir():
                    shutil.copytree(folder, destination / folder.name, dirs_exist_ok=True)
        elif icons.get("image"):
            from icons import generate
            generated = stage / "ladybyte-generated-icons"
            generate(icons["image"], generated)
            for folder in (generated / "android").iterdir():
                shutil.copytree(folder, stage / "src/main/res" / folder.name, dirs_exist_ok=True)
            shutil.rmtree(generated)


def build_app(project, command, config, build, sdk, manifest, abis, safe_path):
    abis = selected_abis(abis)
    if project.kind != "application" or project.features:
        raise ValueError("Android currently requires an application without native i18n/l10n")
    identifier = project.project.get("id", "")
    if not re.fullmatch(r"[A-Za-z][A-Za-z0-9]*(?:\.[A-Za-z][A-Za-z0-9]*)+", identifier):
        raise ValueError("Android requires a reverse-DNS application ID")
    version = project.project.get("version", "1.0.0")
    if not re.fullmatch(r"[0-9]+(?:\.[0-9]+){2}(?:[-+][A-Za-z0-9.-]+)?", version):
        raise ValueError("Android requires a numeric x.y.z version")
    if command == "run" and config == "Release":
        raise ValueError("Run Debug (automatically signed); sign release APKs separately")

    def native_dir(abi):
        return safe_path(project.root, build / abi)

    for abi in abis:
        cache = safe_path(project.root, native_dir(abi) / "CMakeCache.txt")
        if cache.exists() and f"CMAKE_HOME_DIRECTORY:INTERNAL={project.root.as_posix()}" not in cache.read_text().splitlines():
            raise ValueError("Refusing to use an unrelated Android build")
    if command == "clean":
        for abi in abis:
            if (native_dir(abi) / "CMakeCache.txt").is_file():
                subprocess.run(["cmake", "--build", native_dir(abi), "--target", "clean"], check=True)
        safe_path(project.root, build / (project.target + ".apk")).unlink(missing_ok=True)
        return

    android_sdk, ndk, compile_sdk = toolchain()
    if command != "configure":
        java = java_executable()
        java_major = java_runtime_major(java)
        agp, gradle, build_tools = packaging_tools(android_sdk, compile_sdk, java_major)
        print(f"Android SDK {android_sdk} (compile API {api_name(compile_sdk)}), "
              f"build-tools {build_tools.name}, AGP {agp}, Gradle Wrapper {gradle}, Java {java_major}; NDK {ndk.name}", flush=True)
    compiler = checked_tool("lbxc", "LBX_HOST_COMPILER", sdk)
    packer = checked_tool("lbpack", "LADYBYTE_HOST_LBPACK", sdk)
    helper = lbx_functions(compiler)
    deps = os.getenv("LADYBYTE_ANDROID_DEPS_ROOT")
    from android_host_tools import host_tools
    base = safe_path(project.root, build.parent / "dependencies")
    ninja, pkgconfig, host_env = host_tools(base, require_gperf=not deps)
    if deps:
        deps = Path(deps).resolve()
    else:
        from android_deps import source_dependencies
        deps = source_dependencies(base, ndk, abis, MIN_API, pkgconfig, host_env)
    for abi in abis:
        if not (deps / abi / "lib/pkgconfig/pangocairo.pc").is_file():
            raise ValueError(f"Missing target text stack: {deps / abi}")
    source = Path(os.getenv("LADYBYTE_SOURCE_DIR") or
                  (sdk / "android-source" if sdk else Path(__file__).resolve().parent.parent)).resolve()
    if not (source / "cmake/AndroidDependencies.cmake").is_file():
        raise ValueError("Install the Ladybyte Android source SDK or set LADYBYTE_SOURCE_DIR")
    if "LADYBYTE_ANDROID_SDL_SOURCE" not in os.environ:
        safe_path(project.root, build.parent / "SDL3")
    sdl = sdl_source(build.parent)
    native_sources_cache = native_sources(safe_path(project.root, base / "native-sources"), host_env)
    for abi in abis:
        native = native_dir(abi)
        toolchain_file = ndk / "build/cmake/android.toolchain.cmake"
        cache = native / "CMakeCache.txt"
        fresh = []
        if cache.is_file():
            cache_text = cache.read_text()
            for name, actual in (("CMAKE_TOOLCHAIN_FILE", toolchain_file), ("CMAKE_MAKE_PROGRAM", ninja)):
                cached = re.search(rf"^{name}:[^=]+=(.*)$", cache_text, re.M)
                if cached and Path(cached.group(1)).resolve() != actual.resolve():
                    fresh = ["--fresh"]
                    break
        subprocess.run(["cmake", *fresh, "-S", project.root, "-B", native, "-G", "Ninja",
                        f"-DCMAKE_MAKE_PROGRAM={ninja}",
                        f"-DCMAKE_TOOLCHAIN_FILE={ndk / 'build/cmake/android.toolchain.cmake'}",
                        f"-DANDROID_ABI={abi}", f"-DANDROID_PLATFORM=android-{MIN_API}",
                        "-DANDROID_STL=c++_shared", "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
                        f"-DCMAKE_BUILD_TYPE={config}", f"-DLADYBYTE_SOURCE_DIR={source}",
                        f"-DLADYBYTE_MANIFEST={manifest.resolve()}", f"-DLBX_HOST_COMPILER={compiler}",
                        f"-DLADYBYTE_HOST_LBPACK={packer}", f"-DLADYBYTE_LBX_FUNCTIONS={helper}",
                        f"-DLADYBYTE_ANDROID_DEPS_ROOT={deps}", f"-DLADYBYTE_ANDROID_SDL_SOURCE={sdl}",
                        f"-DPKG_CONFIG_EXECUTABLE={pkgconfig}",
                        *[f"-DFETCHCONTENT_SOURCE_DIR_{name.upper()}={path}"
                          for name, path in native_sources_cache.items()]],
                       env=host_env, check=True)
    if command == "configure":
        print(build)
        return
    template = Path(__file__).resolve().parent / "platforms/android"
    build.mkdir(parents=True, exist_ok=True)
    # The packaging project is generated in the build tree. Never overwrite
    # user source files or an existing Android Studio project.
    with tempfile.TemporaryDirectory(prefix="package-", dir=build) as temp:
        stage = Path(temp)
        previous_resources = None
        for abi in abis:
            native = native_dir(abi)
            subprocess.run(["cmake", "--build", native, "--target", project.target], env=host_env, check=True)
            subprocess.run(["cmake", "--install", native, "--prefix", stage,
                            "--component", "LadybyteAndroid"], env=host_env, check=True)
            for name in LIBRARIES:
                library = stage / "lib" / abi / name
                if not library.is_file():
                    raise ValueError(f"Missing native dependency: {library}")
                verify_load_alignment(library.read_bytes(), abi, str(library))
                if name == "libmain.so":
                    verify_android_entry(library, ndk, host_env)
            # The three native objects embed the same catalog; external packages
            # must be identical across the ABI builds as well.
            resources = stage / "bin/resources"
            current = {}
            for file in resources.rglob("*"):
                if file.is_file():
                    with file.open("rb") as f:
                        current[file.relative_to(resources)] = hashlib.file_digest(f, "sha256").hexdigest()
            if previous_resources is not None and current != previous_resources:
                raise ValueError("Resources changed during the multi-ABI build; rebuild the app")
            previous_resources = current
        notices = stage / "bin/licenses"
        notices.mkdir(parents=True, exist_ok=True)
        for label, directory in (("Ladybyte", source), ("SDL3", sdl)):
            for name in ("LICENSE", "LICENSE.txt", "COPYING"):
                file = directory / name
                if file.is_file():
                    shutil.copyfile(file, notices / (label + "-" + name))
        # Include the upstream notices from automatically built source trees.
        for directory in sorted((deps / "source/subprojects").glob("*")):
            if not directory.is_dir() or directory.name == "packagecache":
                continue
            for file in directory.iterdir():
                if file.is_file() and file.name.upper().startswith(("COPYING", "LICENSE", "NOTICE")):
                    dest = notices / directory.name
                    dest.mkdir(exist_ok=True)
                    shutil.copyfile(file, dest / file.name)
        external_notices = deps / abis[0] / "share/licenses"
        if external_notices.is_dir():
            shutil.copytree(external_notices, notices / "external")
        stage_android_project(template, stage, identifier, project.target, version,
                              compile_sdk, agp, build_tools.name, gradle, project.splash, project.icons)
        env = dict(host_env, ANDROID_HOME=str(android_sdk), ANDROID_SDK_ROOT=str(android_sdk))
        subprocess.run(wrapper_command(java, stage, "--project-dir", stage, f"-PsdlSource={sdl}",
                        f"-Pabis={','.join(abis)}", f"-PndkPath={ndk}", "assemble" + config),
                       cwd=stage, env=env, check=True)
        paths = list((stage / "build/outputs/apk" / config.lower()).glob("*.apk"))
        if len(paths) != 1:
            raise ValueError("Expected one APK from Gradle")
        verify_apk(paths[0], abis)
        zipalign = build_tools / ("zipalign.exe" if os.name == "nt" else "zipalign")
        if not zipalign.is_file():
            raise ValueError(f"Missing zipalign in selected Android SDK build-tools {build_tools.name}")
        subprocess.run([zipalign, "-c", "-P", "16", "4", paths[0]], check=True)
        output = safe_path(project.root, build / (project.target + ".apk"))
        shutil.copyfile(paths[0], output)
    if command == "package":
        dest = safe_path(project.root, project.root / "dist/android" / config / output.name)
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(output, dest)
        print(dest, "(unsigned)" if config == "Release" else "(debug signed)")
    elif command == "run":
        adb = android_sdk / "platform-tools" / ("adb.exe" if os.name == "nt" else "adb")
        if not adb.is_file():
            raise ValueError("Install Android SDK platform-tools and connect one device or emulator")
        subprocess.run([adb, "install", "-r", output], check=True)
        subprocess.run([adb, "shell", "am", "start", "-n", identifier + "/org.ladybyte.LadybyteActivity"],
                       check=True)
    else:
        print(output, "(unsigned)" if config == "Release" else "(debug signed)")
