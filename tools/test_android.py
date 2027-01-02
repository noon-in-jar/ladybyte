"""Host-side regression tests; an actual NDK/Gradle/device run is separate."""
import os
import hashlib
import io
from pathlib import Path
import struct
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile

import android
import android_deps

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
    def test_meson_bootstrap_without_system_install(self):
        # A tiny wheel-shaped fixture tests the download/cache path; a real
        # Meson setup/compile/install is exercised separately.
        buffer = io.BytesIO()
        with zipfile.ZipFile(buffer, "w") as archive:
            archive.writestr("mesonbuild/__init__.py", "")
            archive.writestr("mesonbuild/mesonmain.py", "def main(): return 0\n")
            archive.writestr("meson.dist-info/licenses/COPYING", "fixture license")
        data = buffer.getvalue()
        with tempfile.TemporaryDirectory() as work, patch.object(
            android_deps, "MESON_WHEEL_SHA256", hashlib.sha256(data).hexdigest()
        ), patch.object(android_deps, "urlopen", return_value=io.BytesIO(data)) as download:
            base = Path(work) / "build with spaces"
            command = android_deps.meson_command(base)
            self.assertEqual(command[0], sys.executable)
            self.assertTrue(Path(command[1]).is_file())
            self.assertTrue((Path(command[1]).parent / "meson.dist-info/licenses/COPYING").is_file())
            subprocess.run(command, check=True)
            self.assertEqual(android_deps.meson_command(base), command)
            download.assert_called_once_with(android_deps.MESON_WHEEL_URL, timeout=60)

    def test_meson_rejects_corruption_and_retries(self):
        with tempfile.TemporaryDirectory() as work:
            base = Path(work)
            with patch.object(android_deps, "urlopen", return_value=io.BytesIO(b"corrupt")):
                with self.assertRaisesRegex(ValueError, "SHA-256"):
                    android_deps.meson_command(base)
            self.assertEqual(list((base / "host-tools").iterdir()), [])
            with patch.object(android_deps, "urlopen", side_effect=OSError("offline")):
                with self.assertRaisesRegex(ValueError, "Unable to download Meson"):
                    android_deps.meson_command(base)
            self.assertEqual(list((base / "host-tools").iterdir()), [])

    def test_native_source_cache_reused_without_clone(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            repo = root / "upstream"
            repo.mkdir()
            subprocess.run(["git", "init", "-q", repo], check=True)
            (repo / "CMakeLists.txt").write_text("cmake_minimum_required(VERSION 4.0)\n")
            subprocess.run(["git", "-C", repo, "add", "."], check=True)
            subprocess.run(["git", "-C", repo, "-c", "user.name=Test",
                            "-c", "user.email=test@example.invalid", "-c", "commit.gpgsign=false",
                            "commit", "-qm", "source"], check=True)
            revision = subprocess.check_output(["git", "-C", repo, "rev-parse", "HEAD"], text=True).strip()
            subprocess.run(["git", "-C", repo, "tag", "v1"], check=True)
            with patch.object(android, "NATIVE_SOURCES",
                              (("libuv", repo.as_uri(), "v1", revision, "CMakeLists.txt"),)):
                cache = root / "build with spaces"
                first = android.native_sources(cache, os.environ)
                # Remove the upstream; the next configure must not contact it.
                repo.rename(root / "offline")
                self.assertEqual(android.native_sources(cache, os.environ), first)
                (first["libuv"] / "CMakeLists.txt").unlink()
                with self.assertRaisesRegex(ValueError, "Incomplete Android"):
                    android.native_sources(cache, os.environ)

    def test_native_source_pins_match_cmake(self):
        root = CLI.parent.parent / "cmake"
        for name, url, tag, _, _ in android.NATIVE_SOURCES:
            file = root / ("LibuvDependency.cmake" if name == "libuv" else "ZstdDependency.cmake")
            self.assertIn(f"GIT_REPOSITORY {url}", file.read_text())
            self.assertIn(f"GIT_TAG {tag}", file.read_text())

    def test_generated_activity_enables_committed_system_back(self):
        # The Java and manifest must travel together in a fresh staged app.
        template = CLI.parent / "platforms/android"
        import xml.etree.ElementTree as ET
        with tempfile.TemporaryDirectory() as work:
            stage = Path(work)
            android.stage_android_project(template, stage, "org.example.probe",
                "Probe", "0.1.0", "35", "9.1.1", "35.0.0", "9.3.1")
            activity = ET.parse(stage / "src/main/AndroidManifest.xml").find(".//activity")
            self.assertEqual(activity.attrib["{http://schemas.android.com/apk/res/android}enableOnBackInvokedCallback"],
                "true")
            java = (stage / "src/main/java/org/ladybyte/LadybyteActivity.java").read_text()
            self.assertIn("Build.VERSION.SDK_INT >= 33", java)
            self.assertIn("PRIORITY_DEFAULT, callback", java)
            self.assertIn("SDLActivity.onNativeKeyUp(KeyEvent.KEYCODE_BACK)", java)
            self.assertIn("unregisterBack.run()", java)

    def test_presentation_snapshot_and_generated_source(self):
        template = CLI.parent / "platforms/android"
        with tempfile.TemporaryDirectory() as work:
            stage = Path(work) / "stage"
            android.stage_android_project(template, stage, "org.example.probe",
                "Probe", "0.1.0", "35", "9.1.1", "35.0.0", "9.3.1")
            java_dir = stage / "src/main/java/org/ladybyte"
            helper = java_dir / "PresentationSnapshot.java"
            self.assertEqual(helper.read_bytes(),
                (template / "src/main/java/org/ladybyte/PresentationSnapshot.java").read_bytes())
            activity = (java_dir / "LadybyteActivity.java").read_text()
            self.assertIn("getLadybytePresentationSnapshot()", activity)
            self.assertIn("getLadybyteInversionSnapshot()", activity)
            self.assertIn("getLadybyteReducedDataSnapshot()", activity)
            self.assertIn("Manifest.permission.ACCESS_NETWORK_STATE", activity)
            self.assertIn("getRestrictBackgroundStatus()", activity)
            self.assertIn("RESTRICT_BACKGROUND_STATUS_WHITELISTED", activity)
            self.assertNotIn("case ConnectivityManager.RESTRICT_BACKGROUND_STATUS_ENABLED", activity)
            self.assertNotIn("android.permission.ACCESS_NETWORK_STATE",
                (stage / "src/main/AndroidManifest.xml").read_text())
            self.assertIn("Settings.Secure.ACCESSIBILITY_DISPLAY_INVERSION_ENABLED", activity)
            self.assertIn("display.getDisplayId() == Display.DEFAULT_DISPLAY", activity)
            self.assertIn("stopInversionObservation();", activity)
            self.assertIn("surface.getRootView() == decor", activity)
            self.assertIn("surfaceCreated = false;\n            clearPresentation();\n            super.surfaceDestroyed(holder);", activity)
            self.assertIn("presentation.clear();\n        super.onStop();", activity)
            java = shutil.which("java")
            javac = shutil.which("javac")
            if not java:
                self.skipTest("Host JDK not available for pure-Java snapshot test")
            compiler = [javac] if javac else [java, "-m", "jdk.compiler/com.sun.tools.javac.Main"]
            if subprocess.run(compiler + ["-version"], capture_output=True).returncode:
                self.skipTest("Host Java compiler unavailable")
            classes = Path(work) / "classes"
            classes.mkdir()
            source = CLI.parent / "android-tests/PresentationSnapshotTest.java"
            subprocess.run(compiler + ["-d", str(classes), str(helper), str(source)], check=True)
            subprocess.run([java, "-cp", str(classes), "org.ladybyte.PresentationSnapshotTest"], check=True)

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

    def test_android_entry_symbol_validation(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            host = {"linux": "linux-x86_64", "darwin": "darwin-x86_64", "win32": "windows-x86_64"}[sys.platform]
            nm = root / "toolchains/llvm/prebuilt" / host / "bin" / ("llvm-nm.exe" if os.name == "nt" else "llvm-nm")
            nm.parent.mkdir(parents=True)
            nm.touch()
            library = root / "libmain.so"
            for output, valid in (("SDL_main T 100 8\n", True), ("main T 100 8\n", False),
                                  ("SDL_main U 0 0\n", False), ("SDL_main t 100 8\n", False)):
                with patch.object(android.subprocess, "run", return_value=subprocess.CompletedProcess(
                        [], 0, output, "")) as run:
                    if valid:
                        android.verify_android_entry(library, root, {})
                    else:
                        with self.assertRaisesRegex(ValueError, "does not export SDL_main"):
                            android.verify_android_entry(library, root, {})
                    self.assertIn("--dynamic", run.call_args.args[0])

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
            android.stage_android_project(template, stage, "org.example.probe", "Probe", "1.0.0",
                                          (37, 0), "9.1.1", "37.0.0", "9.3.1")
            activity = ET.parse(stage / "src/main/AndroidManifest.xml").find("./application/activity")
            self.assertEqual(activity.attrib["{http://schemas.android.com/apk/res/android}name"],
                             "org.ladybyte.LadybyteActivity")
            java = stage / "src/main/java/org/ladybyte/LadybyteActivity.java"
            self.assertTrue(java.is_file())
            self.assertEqual(java.read_bytes(),
                             (template / "src/main/java/org/ladybyte/LadybyteActivity.java").read_bytes())
            gradle = (stage / "build.gradle.kts").read_text()
            self.assertIn("minSdk = 28", gradle)
            self.assertIn("targetSdk = 35", gradle)
            self.assertIn("compileSdk = 37", gradle)
            self.assertIn('buildToolsVersion = "37.0.0"', gradle)
            self.assertIn('version "9.1.1"', gradle)
            self.assertNotIn("@COMPILE_SDK@", gradle)
            self.assertIn('ndkVersion = ndkProperties.getProperty("Pkg.Revision")', gradle)
            for relative in ("gradlew", "gradlew.bat", "gradle/wrapper/gradle-wrapper.jar", "gradle/wrapper/LICENSE-Gradle.txt"):
                self.assertEqual((stage / relative).read_bytes(), (template / relative).read_bytes())
            jar = stage / "gradle/wrapper/gradle-wrapper.jar"
            self.assertEqual(hashlib.sha256(jar.read_bytes()).hexdigest(), android.WRAPPER_SHA256)
            properties = (stage / "gradle/wrapper/gradle-wrapper.properties").read_text()
            self.assertIn("gradle-9.3.1-bin.zip", properties)
            self.assertIn("distributionSha256Sum=" + android.GRADLE_CHECKSUMS["9.3.1"], properties)
            self.assertEqual(android.wrapper_command("java", stage, "assembleDebug"),
                             ["java", "-Dfile.encoding=UTF-8", "-Dorg.gradle.appname=gradlew",
                              "-jar", jar, "assembleDebug"])
            if os.name != "nt":
                self.assertTrue(os.access(stage / "gradlew", os.X_OK))
            jar.write_bytes(b"corrupt")
            with self.assertRaisesRegex(ValueError, "invalid bundled Gradle Wrapper"):
                android.wrapper_command("java", stage, "assembleDebug")
            minor_stage = stage / "minor"
            android.stage_android_project(template, minor_stage, "org.example.probe", "Probe", "1.0.0",
                                          (36, 1), "8.13.0", "35.0.0", "8.13")
            self.assertIn("compileSdk { version = release(36) { minorApiLevel = 1 } }",
                          (minor_stage / "build.gradle.kts").read_text())

    def test_select_latest_complete_sdk_and_ndk(self):
        with tempfile.TemporaryDirectory() as work:
            sdk = Path(work)
            def platform(name, complete=True):
                path = sdk / "platforms" / name
                path.mkdir(parents=True)
                if complete:
                    (path / "android.jar").touch()
            def ndk(name, revision, complete=True):
                path = sdk / "ndk" / name
                path.mkdir(parents=True)
                if complete:
                    toolchain = path / "build/cmake/android.toolchain.cmake"
                    toolchain.parent.mkdir(parents=True)
                    toolchain.touch()
                (path / "source.properties").write_text(f"Pkg.Revision = {revision}\n")
                return path
            # API 35 is intentionally absent.
            platform("android-36")
            platform("android-37.0")
            platform("android-38.0", False)
            platform("android-Preview")
            old = ndk("29.9.9", "29.9.9")
            lower = ndk("30.0.100", "30.0.100")
            newest = ndk("31.0.10", "31.0.10")
            ndk("99.0.0", "29.0.0") # trust metadata, not folder name
            ndk("32.0.0", "32.0.0", False)
            with patch.dict(os.environ, {"ANDROID_HOME": str(sdk)}, clear=True):
                self.assertEqual(android.toolchain(), (sdk.resolve(), newest.resolve(), (37, 0)))
                with patch.dict(os.environ, {"ANDROID_NDK_HOME": str(lower)}):
                    self.assertEqual(android.toolchain()[1], lower.resolve())
                with patch.dict(os.environ, {"ANDROID_NDK_HOME": str(old)}):
                    with self.assertRaisesRegex(ValueError, "r30 or newer"):
                        android.toolchain()
            with patch.dict(os.environ, {"ANDROID_SDK_ROOT": str(sdk)}, clear=True):
                self.assertEqual(android.toolchain()[2], (37, 0))

    def test_minor_sdk_and_default_mac_path(self):
        with tempfile.TemporaryDirectory() as work:
            home = Path(work)
            sdk = home / "Library/Android/sdk"
            for name in ("android-37.0", "android-37.1", "android-37.10", "android-37.2", "android-Preview"):
                path = sdk / "platforms" / name
                path.mkdir(parents=True)
                (path / "android.jar").touch()
            with patch.dict(os.environ, {"HOME": str(home)}, clear=True), patch("android.sys.platform", "darwin"), patch("android.shutil.which", return_value=None):
                self.assertEqual(android.discover_sdk(), (sdk.resolve(), (37, 10)))
                # A stale explicit path must not prevent use of a valid default.
                with patch.dict(os.environ, {"ANDROID_HOME": str(home / "old-sdk")}):
                    self.assertEqual(android.discover_sdk(), (sdk.resolve(), (37, 10)))
            self.assertEqual(android.gradle_plugin((36, 1))[0], "8.13.0")
            self.assertEqual(android.gradle_plugin((37, 1))[0], "9.3.1")
            self.assertEqual(android.gradle_plugin((37, 2))[0], "9.4.0")
            self.assertEqual(android.compile_sdk_declaration((37, 0)), "compileSdk = 37")

    def test_minimum_sdk_and_ndk(self):
        with tempfile.TemporaryDirectory() as work:
            sdk = Path(work)
            p = sdk / "platforms/android-34"
            p.mkdir(parents=True)
            (p / "android.jar").touch()
            with patch.dict(os.environ, {"ANDROID_HOME": str(sdk)}, clear=True):
                with self.assertRaisesRegex(ValueError, "API 35 or newer"):
                    android.toolchain()
                (p.parent / "android-35").mkdir()
                (p.parent / "android-35/android.jar").touch()
                with self.assertRaisesRegex(ValueError, "NDK r30 or newer"):
                    android.toolchain()

    def test_build_tools_and_gradle_selection(self):
        with tempfile.TemporaryDirectory() as work:
            sdk = Path(work)
            def tools(version, complete=True):
                p = sdk / "build-tools" / version
                p.mkdir(parents=True)
                (p / "source.properties").write_text("Pkg.Revision = " + version + "\n")
                if complete:
                    (p / ("zipalign.exe" if os.name == "nt" else "zipalign")).touch()
                return p
            tools("34.0.0")
            selected = tools("36.0.0")
            tools("37.0.0", False)
            self.assertEqual(android.installed_build_tools(sdk, (35, 0, 0)), selected)
            self.assertEqual(android.installed_build_tools(sdk, (36, 0, 0)), selected)
            with self.assertRaisesRegex(ValueError, "37.0.0 or newer"):
                android.installed_build_tools(sdk, (37, 0, 0))
            self.assertEqual(android.gradle_plugin((35, 0)), ("8.7.3", "8.9", (35, 0, 0)))
            self.assertEqual(android.gradle_plugin((36, 0)), ("8.9.1", "8.11.1", (35, 0, 0)))
            self.assertEqual(android.gradle_plugin((37, 0)), ("9.1.1", "9.3.1", (36, 0, 0)))
            self.assertEqual(android.packaging_tools(sdk, (37, 0)), ("9.1.1", "9.3.1", selected))
            for api in ((35, 0), (36, 0), (36, 1), (37, 0), (37, 1), (37, 2)):
                agp, version, minimum = android.gradle_plugin(api)
                self.assertRegex(android.GRADLE_CHECKSUMS[version], r"^[a-f0-9]{64}$")
                self.assertIn(f"gradle-{version}-bin.zip", android.wrapper_properties(version))

    def test_gradle_selection_for_actual_java_runtime(self):
        for api in ((35, 0), (36, 0), (36, 1), (37, 0), (37, 1), (37, 2)):
            with self.subTest(api=api):
                agp, version, minimum = android.gradle_plugin(api, 27)
                self.assertEqual(version, "9.9.4")
                self.assertGreaterEqual(tuple(map(int, agp.split("."))), (9, 2, 1))
                self.assertEqual(minimum, (36, 0, 0))
                self.assertIn("distributionSha256Sum=" + android.GRADLE_CHECKSUMS[version],
                              android.wrapper_properties(version))
        self.assertEqual(android.gradle_plugin((37, 0), 27), ("9.2.1", "9.9.4", (36, 0, 0)))
        self.assertEqual(android.gradle_plugin((37, 0), 26), ("9.2.1", "9.5.0", (36, 0, 0)))
        self.assertEqual(android.gradle_plugin((37, 1), 27), ("9.3.1", "9.9.4", (36, 0, 0)))
        self.assertEqual(android.gradle_plugin((37, 2), 27), ("9.4.0", "9.9.4", (36, 0, 0)))
        self.assertEqual(android.gradle_plugin((37, 0), 25), ("9.1.1", "9.3.1", (36, 0, 0)))
        self.assertEqual(android.gradle_plugin((35, 0), 25), ("9.1.1", "9.3.1", (36, 0, 0)))
        self.assertEqual(android.gradle_plugin((35, 0), 24), ("8.7.3", "8.14.9", (35, 0, 0)))
        self.assertEqual(android.gradle_plugin((35, 0), 23), ("8.7.3", "8.13", (35, 0, 0)))
        self.assertEqual(android.gradle_plugin((35, 0), 21), android.gradle_plugin((35, 0)))
        for major in (8, 16, 28):
            with self.assertRaisesRegex(ValueError, f"Java {major}"):
                android.gradle_plugin((37, 0), major)

    def test_java_version_detection(self):
        with tempfile.TemporaryDirectory() as work:
            home = Path(work)
            (home / "bin").mkdir()
            java = home / "bin/java"
            java.touch()
            (home / "release").write_text('JAVA_VERSION="27.0.1"\n')
            self.assertEqual(android.java_runtime_major(java), 27)
            (home / "release").unlink()
            # A macOS launcher may not have a JDK release file next to it.
            with patch.object(android.subprocess, "run", return_value=subprocess.CompletedProcess(
                    [], 0, "", "Property settings:\n    java.specification.version = 27\n")) as run:
                self.assertEqual(android.java_runtime_major(java), 27)
                self.assertEqual(run.call_args.args[0], [java, "-XshowSettings:properties", "-version"])
            with patch.object(android.subprocess, "run", return_value=subprocess.CompletedProcess([], 0, "", "")):
                with self.assertRaisesRegex(ValueError, "Unable to determine Java version"):
                    android.java_runtime_major(java)

    def test_cli_rejects_wrong_platform_and_missing_sdk(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            def run(*args, fail=False, env=None, stdout_contains=None):
                result = subprocess.run([sys.executable, CLI, *args], cwd=root,
                                        capture_output=True, text=True, env=env)
                self.assertEqual(result.returncode != 0, fail, result.stderr)
                if stdout_contains:
                    self.assertIn(stdout_contains, result.stdout)
                return result.stderr
            run("init", "--name", "AndroidProbe")
            run("add", "--platforms", "android,web")
            self.assertIn("requires --platform android",
                          run("configure", "--platform", "web", "--abi", "armeabi-v7a", fail=True))
            self.assertIn("unique Android ABIs",
                          run("configure", "--platform", "android", "--abi", "x86_64", "--abi", "x86_64", fail=True))
            env = dict(os.environ, ANDROID_HOME=str(root / "absent"), ANDROID_SDK_ROOT=str(root / "absent"), HOME=str(root / "home"))
            self.assertIn("Android SDK", run("configure", "--platform", "android", fail=True, env=env))
            sdk = root / "sdk"
            platform = sdk / "platforms/android-37.0"
            platform.mkdir(parents=True)
            (platform / "android.jar").touch()
            env.update(ANDROID_HOME=str(sdk), ANDROID_SDK_ROOT=str(sdk))
            # The old CLI would fail with the SDK error here. Reaching NDK
            # validation proves the real command accepts the exact directory.
            self.assertIn("NDK r30 or newer", run("configure", "--platform", "android", fail=True, env=env))
            self.assertIn("NDK r30 or newer", run("build", "--manifest", "ladybyte.toml",
                                                 "--platform", "android", "--config", "Debug", fail=True, env=env))
            # A build with Java and valid SDK metadata but no system Gradle
            # advances to checking native LBX host tooling.
            ndk = sdk / "ndk/31.0.0"
            (ndk / "build/cmake").mkdir(parents=True)
            (ndk / "build/cmake/android.toolchain.cmake").touch()
            (ndk / "source.properties").write_text("Pkg.Revision = 31.0.0\n")
            build_tools = sdk / "build-tools/37.0.0"
            build_tools.mkdir(parents=True)
            (build_tools / "source.properties").write_text("Pkg.Revision = 37.0.0\n")
            suffix = ".exe" if os.name == "nt" else ""
            (build_tools / ("zipalign" + suffix)).touch()
            java_home = root / "jdk"
            (java_home / "bin").mkdir(parents=True)
            for name in ("java", "javac"):
                (java_home / "bin" / (name + suffix)).touch()
            (java_home / "release").write_text('JAVA_VERSION="27.0.1"\n')
            env.update(JAVA_HOME=str(java_home), PATH=str(java_home / "bin"),
                       ANDROID_NDK_HOME=str(ndk), LBX_HOST_COMPILER=str(root / "absent-lbxc"))
            self.assertIn("LBX_HOST_COMPILER", run("build", "--manifest", "ladybyte.toml",
                                                "--platform", "android", "--config", "Debug", fail=True, env=env,
                                                stdout_contains="AGP 9.2.1, Gradle Wrapper 9.9.4, Java 27"))
            run("clean", "--platform", "android")

if __name__ == "__main__":
    unittest.main()
