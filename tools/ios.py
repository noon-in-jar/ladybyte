"""Build UIKit applications with a native LBX compiler and an Apple target SDK."""
import os
from pathlib import Path
import plistlib
import re
import runpy
import shutil
import subprocess
import sys


def build_app(project, command, config, device, build, sdk):
    if sys.platform != "darwin":
        raise ValueError("iOS requires macOS and Xcode")
    if command == "package" or (device and command == "run"):
        raise ValueError("Signed device deployment and IPA packaging are unavailable")
    if project.kind != "application" or project.features:
        raise ValueError("iOS requires an application without i18n or l10n")
    identifier = project.project.get("id", "")
    version = project.project.get("version", "1.0.0")
    if "_" in identifier or not identifier or not re.fullmatch(r"[0-9]+[.][0-9]+[.][0-9]+", version):
        raise ValueError("iOS requires a bundle ID without underscores and a numeric x.y.z version")
    env = os.environ.copy()
    # Host linker flags can select macOS libraries even with an iOS sysroot.
    env.pop("LDFLAGS", None)
    xcode = Path("/Applications/Xcode.app/Contents/Developer")
    if xcode.is_dir() and not env.get("DEVELOPER_DIR"):
        selected = subprocess.run(["xcode-select", "-p"], capture_output=True, text=True)
        if selected.returncode or selected.stdout.strip().endswith("/CommandLineTools"):
            env["DEVELOPER_DIR"] = str(xcode)

    def run(*args):
        subprocess.run(args, env=env, check=True)

    modules = Path(__file__).resolve().parent.parent / "modules"
    source = modules / "ios"
    cache = build / "CMakeCache.txt"
    if cache.exists():
        lines = cache.read_text().splitlines()
        if (f"CMAKE_HOME_DIRECTORY:INTERNAL={source}" not in lines or
                f"root:PATH={project.root}" not in lines):
            raise ValueError("Refusing to use an unrelated iOS build")
    if command == "clean":
        if cache.exists():
            run("cmake", "--build", build, "--target", "clean")
        return
    ui = Path(project.ui)
    has_headers = any(ui.rglob("*.lbxh"))
    has_cpp = any(file.is_file() for ext in ("*.cpp", "*.cc", "*.cxx") for file in ui.rglob(ext))
    if not project.lbx and not has_cpp:
        raise ValueError("Provide mountApplication(Context&) in an LBX entry or a C++ source under the UI directory")
    compiler = ""
    if project.lbx or has_headers:
        compiler = os.getenv("LBX_HOST_COMPILER") or (sdk.parents[2] / "bin/lbxc" if sdk else shutil.which("lbxc"))
        if not compiler or not Path(compiler).is_file():
            raise ValueError("Set LBX_HOST_COMPILER to the native lbxc executable")
    platform = "iphoneos" if device else "iphonesimulator"
    run("xcrun", "--sdk", platform, "--show-sdk-path")
    # Reinitialize only the three cache entries seeded by LDFLAGS on earlier runs.
    run("cmake", "-S", source, "-B", build, "-G", "Ninja", "-DCMAKE_SYSTEM_NAME=iOS",
        "-UCMAKE_EXE_LINKER_FLAGS", "-UCMAKE_SHARED_LINKER_FLAGS", "-UCMAKE_MODULE_LINKER_FLAGS",
        f"-DCMAKE_OSX_SYSROOT={platform}", "-DCMAKE_OSX_DEPLOYMENT_TARGET=15.0",
        f"-DCMAKE_BUILD_TYPE={config}", f"-Droot:PATH={project.root}", f"-Dapp={project.target}",
        f"-Didentifier={identifier}", f"-Dversion={version}", f"-Dcompiler={compiler}",
        f"-Dui={project.ui}", f"-Dentry={project.lbx}", f"-Dincludes={';'.join(project.includes)}")
    if command == "configure":
        print(build)
        return
    run("cmake", "--build", build, "--target", project.target)
    bundle = build / (project.target + ".app")
    assets = runpy.run_path(str(modules / "web/bundle.py"))["public_assets"]
    _, paths, _, files = assets(project.config, project.resources)
    directory = bundle / "assets"
    if directory.exists():
        for old in directory.iterdir():
            if re.fullmatch(r"[0-9a-f]{64}\.[a-z0-9]+", old.name) and "assets/" + old.name not in files:
                old.unlink()
    for name, data in files.items():
        path = bundle / name
        path.parent.mkdir(exist_ok=True)
        path.write_bytes(data)
    (bundle / "LadybyteAssets.plist").write_bytes(plistlib.dumps(paths))
    if not device:
        run("codesign", "--force", "--sign", "-", bundle)
    if command == "check":
        run("plutil", "-lint", bundle / "Info.plist", bundle / "LadybyteAssets.plist")
        if not device:
            run("codesign", "--verify", bundle)
    print(bundle)
    if command == "run":
        run("xcrun", "simctl", "install", "booted", bundle)
        run("xcrun", "simctl", "launch", "booted", identifier)
