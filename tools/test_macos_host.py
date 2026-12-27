"""Host-side validation of AppKit CLI/build dispatch; not an Apple SDK test."""
import os
from pathlib import Path
import plistlib
import runpy
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import macos

CLI = Path(__file__).with_name("ladybyte")


class AppKitHost(unittest.TestCase):
    def test_requires_macos(self):
        with patch.object(macos.sys, "platform", "linux"):
            with self.assertRaisesRegex(ValueError, "requires macOS"):
                macos.build_app(None, "configure", "Debug", Path("."), None)

    def test_configure_pure_cpp_and_isolated_bundle(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            ui = root / "ui"; ui.mkdir()
            (ui / "View.cpp").write_text("// imperative C++")
            sdk = root / "MacOSX.sdk"; sdk.mkdir()
            build = root / "build/mac/Debug/appkit"
            project = SimpleNamespace(kind="application", features=[], lbx="",
                project={"id":"com.example.probe", "version":"0.1.0"}, root=root, build=root / "build",
                target="Probe", ui=str(ui), includes=[str(ui)])
            def fake_run(args, **kwargs):
                return SimpleNamespace(stdout=str(sdk)+"\n", returncode=0)
            with (patch.object(macos.sys, "platform", "darwin"),
                  patch.dict(os.environ, {"DEVELOPER_DIR":"/test/Xcode"}),
                  patch.object(macos.subprocess, "run", side_effect=fake_run) as run):
                macos.build_app(project, "configure", "Debug", build, None)
                args = next(call.args[0] for call in run.call_args_list if call.args[0][0] == "cmake")
                self.assertEqual(args[2].name, "macos")
                self.assertEqual(args[4], build)
                self.assertIn(f"-DCMAKE_OSX_SYSROOT={sdk}", args)
                self.assertIn("-Dcompiler=", args)
                self.assertIn("-Dentry=", args)
            with patch.object(macos.sys,"platform","darwin"):
                with self.assertRaisesRegex(ValueError,"packaging"):
                    macos.build_app(project,"package","Release",build,None)

    def test_packaging_uses_macos_resource_directory(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            resources = root / "resources"; (resources/"styles").mkdir(parents=True)
            (resources/"styles/main.css").write_text("label {color: red;}")
            config = root/"resources.toml"
            config.write_text('''[resources]
root = "resources"
[[package]]
name = "styles"
mount = "app://"
include = ["styles/**"]
''')
            bundle = root/"Probe.app/Contents/Resources"; bundle.mkdir(parents=True)
            project=SimpleNamespace(config=config,resources=resources,styles=["app://styles/main.css"])
            modules=Path(__file__).resolve().parents[1]/"modules"
            macos.package_resources(project,modules,bundle)
            paths=plistlib.loads((bundle/"LadybyteAssets.plist").read_bytes())
            self.assertEqual((bundle/paths["app://styles/main.css"]).read_text(), "label {color: red;}")

    def test_cli_rejects_backend_for_non_mac_platform(self):
        with tempfile.TemporaryDirectory() as work:
            root=Path(work)
            subprocess.run([sys.executable,CLI,"init"],cwd=root,check=True)
            subprocess.run([sys.executable,CLI,"add","--platforms","mac,web"],cwd=root,check=True)
            result=subprocess.run([sys.executable,CLI,"build","--platform","web","--backend","appkit"],cwd=root,text=True,capture_output=True)
            self.assertNotEqual(result.returncode,0)
            self.assertIn("--backend requires --platform mac",result.stderr)


if __name__ == "__main__":
    unittest.main()
