"""Host-independent CLI regression checks; no Apple SDK is simulated."""
from pathlib import Path
import tempfile
import plistlib
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import ios


class IOSHost(unittest.TestCase):
    def test_pure_imperative_configure_does_not_require_lbxc(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            ui = root / "ui"
            ui.mkdir()
            (ui / "view.cpp").write_text("// portable C++")
            project = SimpleNamespace(kind="application", features=[], lbx="",
                                      project={"id": "com.example.probe", "version": "0.1.0"},
                                      root=root, build=root / "build", target="Probe", ui=str(ui),
                                      includes=[str(ui)])
            with patch.object(ios.sys, "platform", "darwin"), patch.object(ios.subprocess, "run") as run:
                ios.build_app(project, "configure", "Debug", False, root / "build", None)
                invocation = next(call.args[0] for call in run.call_args_list if call.args[0][0] == "cmake")
                self.assertIn("-Dcompiler=", invocation)
                self.assertIn("-Dentry=", invocation)
                self.assertIn("-DCMAKE_SYSTEM_NAME=iOS", invocation)
            (ui / "view.cpp").unlink()
            with patch.object(ios.sys, "platform", "darwin"):
                with self.assertRaisesRegex(ValueError, "mountApplication"):
                    ios.build_app(project, "configure", "Debug", False, root / "build", None)

    def test_stylesheets_are_packaged_with_bundled_uri_map(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            resources = root / "resources"
            (resources / "styles").mkdir(parents=True)
            (resources / "styles/main.css").write_text('@import "theme.css"; panel { gap: 8px; }')
            (resources / "styles/theme.css").write_text(':root { color: red; }')
            (resources / "styles/private.css").write_text("button { color: blue; }")
            config = root / "resources.toml"
            config.write_text("""[resources]
root = "resources"
[[package]]
name = "styles"
mount = "app://"
include = ["styles/**"]
exclude = ["styles/private.css"]
""")
            bundle = root / "Probe.app"
            bundle.mkdir()
            modules = Path(__file__).resolve().parents[1] / "modules"
            project = SimpleNamespace(config=config, resources=resources, styles=["app://styles/main.css"])
            ios.package_resources(project, modules, bundle)
            paths = plistlib.loads((bundle / "LadybyteAssets.plist").read_bytes())
            self.assertEqual(set(paths), {"app://styles/main.css", "app://styles/theme.css"})
            self.assertEqual((bundle / paths["app://styles/theme.css"]).read_text(), ':root { color: red; }')
            self.assertEqual(plistlib.loads((bundle / "LadybyteStyleSheets.plist").read_bytes()), project.styles)
            project.styles = ["app://styles/private.css"]
            with self.assertRaisesRegex(ValueError, "Missing iOS global stylesheet"):
                ios.package_resources(project, modules, bundle)

    def test_cross_build_requires_apple_host(self):
        with patch.object(ios.sys, "platform", "linux"):
            with self.assertRaisesRegex(ValueError, "macOS"):
                ios.build_app(None, "configure", "Debug", False, Path("."), None)


if __name__ == "__main__":
    unittest.main()
