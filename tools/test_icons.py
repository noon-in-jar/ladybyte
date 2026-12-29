"""Icon conversion tests use only the Python standard library."""
from pathlib import Path
import struct
import tempfile
import unittest
import zlib
import runpy
import json
import os
import plistlib
import shutil
import subprocess
import sys

import icons


def png(size=4):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    header = struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)
    rows = b"".join(b"\0" + bytes((30, 80, 140, 255)) * size for _ in range(size))
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b"")


class Icons(unittest.TestCase):
    def test_generates_platform_asset_sets(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "icon.png"
            source.write_bytes(png())
            output = root / "generated"
            icons.generate(source, output)
            self.assertEqual(struct.unpack_from("<HHH", (output / "windows.ico").read_bytes()), (0, 1, 7))
            self.assertEqual((output / "macos.icns").read_bytes()[:4], b"icns")
            self.assertEqual((output / "web/favicon.ico").read_bytes(), (output / "windows.ico").read_bytes())
            self.assertEqual(struct.unpack_from(">II", (output / "android/mipmap-xxxhdpi/ic_launcher.png").read_bytes(), 16), (192, 192))
            app_icon = __import__("json").loads((output / "ios/AppIcon.appiconset/Contents.json").read_text())
            self.assertEqual(app_icon["images"][0]["size"], "1024x1024")
            self.assertEqual(struct.unpack_from(">II", (output / "linux/icon.png").read_bytes(), 16), (512, 512))

    def test_web_and_ios_package_references(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "icon.png"
            source.write_bytes(png())
            web = runpy.run_path(str(Path(__file__).resolve().parents[1] / "modules/web/bundle.py"))
            markup = web["icon_markup"](root / "site", {"image": str(source)})
            self.assertIn("apple-touch-icon", markup)
            self.assertTrue((root / "site/site.webmanifest").is_file())
            self.assertTrue((root / "site/favicon.ico").is_file())
            native_ico = root / "native.ico"
            native_ico.write_bytes((root / "site/favicon.ico").read_bytes())
            native_markup = web["icon_markup"](root / "site-native", {"web": str(native_ico)})
            self.assertNotIn("apple-touch-icon", native_markup)
            self.assertEqual((root / "site-native/favicon.ico").read_bytes(), native_ico.read_bytes())

            import plistlib
            import splash
            bundle = root / "Probe.app"
            bundle.mkdir()
            (bundle / "Info.plist").write_bytes(plistlib.dumps({"CFBundleIdentifier": "org.example.probe"}))
            catalog = root / "build/LadybyteLaunch.xcassets/AppIcon.appiconset"
            catalog.mkdir(parents=True)
            calls = []
            def run(*args): calls.append(args)
            splash.ios_launch(bundle, splash.settings({}, root), run, "iphonesimulator", root / "build", True)
            self.assertIn("--app-icon", calls[0])
            self.assertEqual(plistlib.loads((bundle / "Info.plist").read_bytes())["CFBundleIconName"], "AppIcon")

    def test_manifest_native_paths_and_fallback_are_independent(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            cli = Path(__file__).with_name("ladybyte")
            project = root / "Probe"
            subprocess.run([sys.executable, cli, "create", project, "--name", "Probe"], check=True)
            (project / "fallback.png").write_bytes(png())
            (project / "native.ico").write_bytes(b"native ico fixture")
            (project / "native.icns").write_bytes(b"native icns fixture")
            (project / "native.png").write_bytes(png())
            mipmap = project / "res/mipmap-mdpi"
            mipmap.mkdir(parents=True)
            (mipmap / "ic_launcher.png").write_bytes(png())
            catalog = project / "AppIcon.appiconset"
            catalog.mkdir()
            (catalog / "light.png").write_bytes(png())
            (catalog / "dark.png").write_bytes(png())
            (catalog / "Contents.json").write_text(json.dumps({"images": [
                {"filename": "light.png"}, {"filename": "dark.png"}]}))
            path = project / "ladybyte.toml"
            original = path.read_text()
            paths = dict(image="fallback.png", windows="native.ico", mac="native.icns",
                         linux="native.png", android="res", ios="AppIcon.appiconset", web="native.ico")
            path.write_text(original + "\n[icons]\n" + "".join(f'{key} = "{value}"\n' for key, value in paths.items()))
            manifest = json.loads(subprocess.check_output([sys.executable, cli, "manifest", "--manifest", path]))
            self.assertEqual(manifest["icons"], {key: str((project / value).resolve()) for key, value in paths.items()})
            path.write_text(original + '\n[icons]\nandroid = "res"\n')
            manifest = json.loads(subprocess.check_output([sys.executable, cli, "manifest", "--manifest", path]))
            self.assertEqual(manifest["icons"], {"android":str(project / "res")})
            for invalid in ('web = "missing.ico"', 'android = "fallback.png"', 'unknown = "fallback.png"',
                            'image = "../fallback.png"'):
                path.write_text(original + "\n[icons]\n" + invalid)
                failure = subprocess.run([sys.executable, cli, "manifest", "--manifest", path], capture_output=True)
                self.assertNotEqual(failure.returncode, 0)
            (catalog / "Contents.json").write_text('{"images":[{"filename":"../fallback.png"}]}')
            with self.assertRaisesRegex(ValueError, "icons.ios"):
                icons.settings({"ios":"AppIcon.appiconset"}, project)

    def test_web_native_ico_is_not_overridden_by_fallback_png(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "fallback.png"
            source.write_bytes(png())
            native = root / "native.ico"
            native.write_bytes(b"native ico fixture")
            web = runpy.run_path(str(Path(__file__).resolve().parents[1] / "modules/web/bundle.py"))
            site = root / "site"
            markup = web["icon_markup"](site, {"image":str(source), "web":str(native)})
            self.assertEqual(markup.count('rel="icon"'), 1)
            self.assertIn('rel="manifest"', markup)
            self.assertEqual((site / "favicon.ico").read_bytes(), native.read_bytes())
            self.assertTrue((site / "icon-512.png").is_file())
            self.assertFalse((site / ".ladybyte-icons").exists())
            web["icon_markup"](site, {"web":str(native)})
            self.assertFalse((site / "site.webmanifest").exists())
            self.assertFalse((site / "icon-512.png").exists())
            web["icon_markup"](site, {})
            self.assertFalse((site / "favicon.ico").exists())

    def test_ios_native_catalog_rebuild_removes_stale_files_and_metadata(self):
        import ios
        import splash
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            native = root / "AppIcon.appiconset"
            native.mkdir()
            (native / "light.png").write_bytes(png())
            (native / "dark.png").write_bytes(png())
            (native / "Contents.json").write_text('{"images":[{"filename":"light.png"},{"filename":"dark.png"}]}')
            build = root / "build"
            self.assertTrue(ios.stage_app_icon({"ios": str(native)}, build))
            catalog = build / "LadybyteLaunch.xcassets"
            (catalog / "LadybyteSplash.imageset").mkdir()
            destination = catalog / "AppIcon.appiconset"
            self.assertEqual((destination / "dark.png").read_bytes(), (native / "dark.png").read_bytes())
            (destination / "old.png").write_bytes(b"stale")
            self.assertTrue(ios.stage_app_icon({"ios": str(native)}, build))
            self.assertFalse((destination / "old.png").exists())
            self.assertTrue((catalog / "LadybyteSplash.imageset").is_dir())
            bundle = root / "Probe.app"
            bundle.mkdir()
            (bundle / "Info.plist").write_bytes(plistlib.dumps({"CFBundleIdentifier":"org.example.probe"}))
            def run(*args):
                if "actool" in args:
                    partial = Path(args[args.index("--output-partial-info-plist")+1])
                    partial.write_bytes(plistlib.dumps({"CFBundleIcons":{"CFBundlePrimaryIcon":{"CFBundleIconName":"AppIcon"}}}))
            splash.ios_launch(bundle,splash.settings({},root),run,"iphonesimulator",build,True)
            info = plistlib.loads((bundle / "Info.plist").read_bytes())
            self.assertEqual(info["CFBundleIconName"], "AppIcon")
            self.assertIn("CFBundleIcons", info)
            self.assertFalse(ios.stage_app_icon({}, build))
            splash.ios_launch(bundle,splash.settings({},root),run,"iphonesimulator",build,False)
            info = plistlib.loads((bundle / "Info.plist").read_bytes())
            self.assertNotIn("CFBundleIconName", info)
            self.assertNotIn("CFBundleIcons", info)
            self.assertTrue((native / "dark.png").is_file())

    @unittest.skipUnless(sys.platform.startswith("linux") and shutil.which("cmake") and shutil.which("ninja"),
                         "requires Linux CMake and Ninja")
    def test_cmake_linux_icon_install_uses_override_or_fallback(self):
        repo = Path(__file__).resolve().parents[1]
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "fallback.png"
            source.write_bytes(png())
            override = root / "native.png"
            override.write_bytes(png(8))
            (root / "CMakeLists.txt").write_text(f"""
cmake_minimum_required(VERSION 3.25)
project(Probe NONE)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
include("{repo}/cmake/LadybyteProject.cmake")
_ladybyte_project_icon(Probe linux "${{payload}}" org.example.probe "{repo}/tools")
""")
            for name, options in (("native", {"image":str(source), "linux":str(override)}),
                                  ("fallback", {"image":str(source)})):
                build = root / ("build-" + name)
                prefix = root / ("install-" + name)
                subprocess.run(["cmake", "-S", root, "-B", build, "-G", "Ninja",
                                "-Dpayload="+json.dumps({"icons":options})], check=True, capture_output=True)
                subprocess.run(["cmake", "--install", build, "--prefix", prefix], check=True, capture_output=True)
                icon = prefix / "share/icons/hicolor/512x512/apps/org.example.probe.png"
                self.assertTrue(icon.is_file())
                if name == "native":
                    self.assertEqual(icon.read_bytes(), override.read_bytes())
                else:
                    self.assertEqual(struct.unpack_from(">II", icon.read_bytes(), 16), (512,512))

    @unittest.skipUnless(shutil.which("cmake") and shutil.which("ninja"), "requires CMake and Ninja")
    def test_cmake_web_override_only_and_changed_favicon_rebuild(self):
        repo = Path(__file__).resolve().parents[1]
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            project = root / "Probe"
            cli = repo / "tools/ladybyte"
            subprocess.run([sys.executable, cli, "create", project, "--name", "Probe"], check=True)
            source = project / "native.ico"
            source.write_bytes(b"first native ico")
            manifest = project / "ladybyte.toml"
            manifest.write_text(manifest.read_text()+'\n[icons]\nweb = "native.ico"\n')
            payload = json.loads(subprocess.check_output([sys.executable,cli,"manifest","--manifest",manifest]))
            harness = root / "harness"
            harness.mkdir()
            (harness / "CMakeLists.txt").write_text(f"""
cmake_minimum_required(VERSION 3.25)
project(Probe NONE)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
include("{repo}/modules/web/ProjectSite.cmake")
set(json "${{payload}}")
string(JSON config GET "${{json}}" config)
string(JSON splash GET "${{json}}" splash)
set(path "{manifest}")
set(styles {" ".join(payload["styles"])})
add_custom_target(Probe)
ladybyte_web_site(Probe "{repo}/modules/web" "${{CMAKE_CURRENT_BINARY_DIR}}/site")
""")
            build = root / "build"
            subprocess.run(["cmake", "-S", harness, "-B", build, "-G", "Ninja",
                            "-Dpayload="+json.dumps(payload)], check=True, capture_output=True)
            def rebuild():
                subprocess.run(["cmake", "--build", build, "--target", "Probe-site"], check=True, capture_output=True)
            rebuild()
            favicon = build / "site/favicon.ico"
            self.assertEqual(favicon.read_bytes(), source.read_bytes())
            source.write_bytes(b"updated native ico")
            rebuild()
            self.assertEqual(favicon.read_bytes(), source.read_bytes())
            favicon.unlink()
            rebuild()
            self.assertEqual(favicon.read_bytes(), source.read_bytes())
            self.assertFalse((build / "site/site.webmanifest").exists())

    def test_requires_square_png(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "bad.png"
            source.write_bytes(b"not a png")
            with self.assertRaises(ValueError):
                icons.settings({"image": "bad.png"}, root)


if __name__ == "__main__":
    unittest.main()
