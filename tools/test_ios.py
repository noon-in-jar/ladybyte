"""Build the generated UIKit app from an installed SDK on a Mac with Xcode."""
import os
from pathlib import Path
import plistlib
import subprocess
import sys
import tempfile


def exercise(cli, root):
    env = dict(os.environ, LDFLAGS="-lmissing_macos_host_library")

    def run(*args, fail=False):
        result = subprocess.run([cli, *args], cwd=root, env=env, text=True, stderr=subprocess.PIPE)
        assert (result.returncode != 0) == fail, result.stderr
        return result.stderr

    run("init", "--name", "NativeProbe")
    run("add", "--platform", "ios")
    run("configure", "--platform", "ios")
    cache = root / "build/ios/Debug/CMakeCache.txt"
    assert env["LDFLAGS"] not in cache.read_text()
    # Simulate a build directory configured by the previous CLI.
    text = cache.read_text()
    for kind in ("EXE", "SHARED", "MODULE"):
        key = f"CMAKE_{kind}_LINKER_FLAGS:STRING="
        assert key in text
        text = text.replace(key, key + env["LDFLAGS"] + " ")
    cache.write_text(text)
    run("build", "--platform", "ios")
    assert env["LDFLAGS"] not in cache.read_text()
    simulator = root / "build/ios/Debug/NativeProbe.app"
    info = plistlib.loads((simulator / "Info.plist").read_bytes())
    assert info["CFBundleIdentifier"] == "com.example.nativeprobe"
    assert "UIApplicationSceneManifest" in info
    assets = plistlib.loads((simulator / "LadybyteAssets.plist").read_bytes())
    for uri in ("app://images/background.png", "builtin://icons/mark.png"):
        assert (simulator / assets[uri]).read_bytes() == (root / "resources" / uri.split("://")[1]).read_bytes()
    subprocess.run(["codesign", "--verify", simulator], check=True)
    run("build", "--platform", "ios", "--device")
    # otool can print either platform names or Mach-O platform numbers.
    device = simulator.parent / "device" / simulator.name
    for path, expected in [(simulator, {"platform IOSSIMULATOR", "platform 7"}),
                           (device, {"platform IOS", "platform 2"})]:
        output = subprocess.check_output(["otool", "-l", path / "NativeProbe"], text=True)
        assert expected.intersection(line.strip() for line in output.splitlines()), output
    assert "deployment" in run("run", "--platform", "ios", "--device", fail=True)
    run("clean", "--platform", "ios")
    assert not (simulator / "NativeProbe").exists()


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="Ladybyte-iOS-") as work:
        exercise(Path(sys.argv[1]).resolve(), Path(work).resolve())
