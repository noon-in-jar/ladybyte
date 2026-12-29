"""Icon conversion tests use only the Python standard library."""
from pathlib import Path
import struct
import tempfile
import unittest
import zlib
import runpy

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

    def test_requires_square_png(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "bad.png"
            source.write_bytes(b"not a png")
            with self.assertRaises(ValueError):
                icons.settings({"image": "bad.png"}, root)


if __name__ == "__main__":
    unittest.main()
