"""Host-side regression tests; an actual NDK/Gradle/device run is separate."""
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
import zipfile

import android

CLI = Path(__file__).with_name("ladybyte")


def elf(abi):
    cls, machine = android.ELF[abi]
    data = bytearray(120)
    data[:6] = b"\x7fELF" + bytes([cls, 1])
    struct.pack_into("<HH", data, 16, 3, machine)
    if cls == 2:
        struct.pack_into("<Q", data, 32, 64)
        struct.pack_into("<HH", data, 54, 56, 1)
        struct.pack_into("<I", data, 64, 1)
        struct.pack_into("<Q", data, 112, 16384)
    return data


class Android(unittest.TestCase):
    def test_abis(self):
        self.assertEqual(android.selected_abis(None), list(android.ABIS))
        self.assertEqual(android.selected_abis(["arm64-v8a"]), ["arm64-v8a"])
        for bad in (["x86"], ["arm64-v8a", "arm64-v8a"], ["arm64"]):
            with self.assertRaises(ValueError):
                android.selected_abis(bad)

    def test_elf_verification(self):
        for abi in android.ABIS:
            android.verify_elf(elf(abi), abi, "libmain.so")
            for other in android.ABIS:
                if other != abi:
                    with self.assertRaises(ValueError):
                        android.verify_elf(elf(other), abi, "libmain.so")
        with self.assertRaises(ValueError):
            android.verify_elf(b"not an executable", android.ABIS[0], "libmain.so")

    def test_alignment(self):
        for abi in android.ABIS[1:]:
            data = elf(abi)
            android.verify_load_alignment(data, abi, "libmain.so")
            struct.pack_into("<Q", data, 112, 4096)
            with self.assertRaises(ValueError):
                android.verify_load_alignment(data, abi, "libmain.so")

    def test_apk_verification(self):
        with tempfile.TemporaryDirectory() as work:
            apk = Path(work) / "probe.apk"
            def create(skip=None, wrong=None):
                with zipfile.ZipFile(apk, "w") as archive:
                    archive.writestr("AndroidManifest.xml", b"fixture")
                    archive.writestr("assets/resources/resources.lbc", b"fixture")
                    for abi in android.ABIS:
                        for name in android.LIBRARIES:
                            if (abi, name) != skip:
                                archive.writestr(f"lib/{abi}/{name}", elf("x86_64" if (abi, name) == wrong else abi))
            create()
            android.verify_apk(apk, android.ABIS)
            create(skip=("arm64-v8a", "libmain.so"))
            with self.assertRaises(ValueError):
                android.verify_apk(apk, android.ABIS)
            create(wrong=("armeabi-v7a", "libSDL3.so"))
            with self.assertRaises(ValueError):
                android.verify_apk(apk, android.ABIS)

    def test_generated_activity(self):
        import xml.etree.ElementTree as ET
        with tempfile.TemporaryDirectory() as work:
            stage = Path(work)
            template = CLI.parent / "platforms/android"
            android.stage_android_project(template, stage, "org.example.probe", "Probe", "1.0.0")
            activity = ET.parse(stage / "src/main/AndroidManifest.xml").find("./application/activity")
            self.assertEqual(activity.attrib["{http://schemas.android.com/apk/res/android}name"],
                             "org.ladybyte.LadybyteActivity")
            java = stage / "src/main/java/org/ladybyte/LadybyteActivity.java"
            self.assertTrue(java.is_file())
            self.assertEqual(java.read_bytes(),
                             (template / "src/main/java/org/ladybyte/LadybyteActivity.java").read_bytes())
            self.assertIn("minSdk = 28", (stage / "build.gradle.kts").read_text())

    def test_cli_rejects_wrong_platform_and_missing_sdk(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            def run(*args, fail=False, env=None):
                result = subprocess.run([sys.executable, CLI, *args], cwd=root,
                                        capture_output=True, text=True, env=env)
                self.assertEqual(result.returncode != 0, fail, result.stderr)
                return result.stderr
            run("init", "--name", "AndroidProbe")
            run("add", "--platforms", "android,web")
            self.assertIn("requires --platform android",
                          run("configure", "--platform", "web", "--abi", "armeabi-v7a", fail=True))
            self.assertIn("unique Android ABIs",
                          run("configure", "--platform", "android", "--abi", "x86_64", "--abi", "x86_64", fail=True))
            env = dict(os.environ, ANDROID_HOME=str(root / "absent"))
            self.assertIn("Android SDK", run("configure", "--platform", "android", fail=True, env=env))
            run("clean", "--platform", "android")

if __name__ == "__main__":
    unittest.main()
