"""Opt-in native AppKit application builder. SDL remains the existing Mac backend."""
import os
import plistlib
from pathlib import Path
import re
import shutil
import subprocess
import sys

from ios import package_resources


def build_app(project, command, config, build, sdk):
    if sys.platform != "darwin":
        raise ValueError("The AppKit backend requires macOS and an Apple SDK")
    if project.kind != "application" or project.features:
        raise ValueError("AppKit currently supports applications without i18n or l10n")
    if command == "package":
        raise ValueError("AppKit packaging is not implemented yet; build produces an ad-hoc-signed .app")
    identifier = project.project.get("id", "")
    version = project.project.get("version", "1.0.0")
    if not identifier or "_" in identifier or not re.fullmatch(r"[0-9]+[.][0-9]+[.][0-9]+", version):
        raise ValueError("AppKit requires a bundle ID without underscores and a numeric x.y.z version")
    env = os.environ.copy()
    xcode = Path("/Applications/Xcode.app/Contents/Developer")
    if xcode.is_dir() and not env.get("DEVELOPER_DIR"):
        selected = subprocess.run(["xcode-select", "-p"], capture_output=True, text=True)
        if selected.returncode or selected.stdout.strip().endswith("/CommandLineTools"):
            env["DEVELOPER_DIR"] = str(xcode)

    def run(*args, **kwargs):
        return subprocess.run(args, env=env, check=True, **kwargs)

    modules = Path(__file__).resolve().parent.parent / "modules"
    source = modules / "macos"
    cache = build / "CMakeCache.txt"
    if cache.exists():
        lines = cache.read_text().splitlines()
        if (f"CMAKE_HOME_DIRECTORY:INTERNAL={source}" not in lines or
                f"root:PATH={project.root}" not in lines):
            raise ValueError("Refusing to use an unrelated AppKit build")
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
    sysroot = run("xcrun", "--sdk", "macosx", "--show-sdk-path", text=True, capture_output=True).stdout.strip()
    if not sysroot or not Path(sysroot).is_dir():
        raise ValueError("Select a valid macOS SDK using Xcode or Command Line Tools")
    run("cmake", "-S", source, "-B", build, "-G", "Ninja", "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
        f"-DCMAKE_OSX_SYSROOT={sysroot}", "-DCMAKE_OSX_DEPLOYMENT_TARGET=13.0",
        f"-DCMAKE_BUILD_TYPE={config}", f"-Droot:PATH={project.root}", f"-Dproject_build:PATH={project.build}", f"-Dapp={project.target}",
        f"-Didentifier={identifier}", f"-Dversion={version}", f"-Dcompiler={compiler}",
        f"-Dui={project.ui}", f"-Dentry={project.lbx}", f"-Dincludes={';'.join(project.includes)}")
    if command == "configure":
        print(build)
        return
    run("cmake", "--build", build, "--target", project.target)
    bundle = build / (project.target + ".app")
    resources = bundle / "Contents/Resources"
    resources.mkdir(parents=True, exist_ok=True)
    package_resources(project, modules, resources)
    mac_icon = project.icons and (project.icons.get("mac") or project.icons.get("image"))
    if mac_icon:
        if project.icons.get("mac"):
            shutil.copyfile(project.icons["mac"], resources / "AppIcon.icns")
        else:
            from icons import generate
            generated = build / "ladybyte-generated-icons"
            generate(project.icons["image"], generated)
            shutil.copyfile(generated / "macos.icns", resources / "AppIcon.icns")
        info = bundle / "Contents/Info.plist"
        data = plistlib.loads(info.read_bytes())
        data["CFBundleIconFile"] = "AppIcon"
        info.write_bytes(plistlib.dumps(data))
    else:
        (resources / "AppIcon.icns").unlink(missing_ok=True)
        info = bundle / "Contents/Info.plist"
        data = plistlib.loads(info.read_bytes())
        data.pop("CFBundleIconFile", None)
        info.write_bytes(plistlib.dumps(data))
    from splash import apple_resources
    apple_resources(resources, project.splash)
    run("codesign", "--force", "--sign", "-", bundle)
    if command == "check":
        run("plutil", "-lint", bundle / "Contents/Info.plist", resources / "LadybyteAssets.plist", resources / "LadybyteStyleSheets.plist")
        run("codesign", "--verify", bundle)
    print(bundle)
    if command == "run":
        run("open", "-n", "-W", bundle)
