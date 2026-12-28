"""Filesystem and manifest regressions, without requiring any target SDK."""
from pathlib import Path
import runpy
import os
import subprocess
import sys
import tempfile
import tomllib
import unittest
from unittest.mock import patch

cli = Path(__file__).with_name("ladybyte").resolve()
api = runpy.run_path(str(cli))


class Startup(unittest.TestCase):
    @patch("shutil.which", return_value=None)
    def test_unsupported_python(self, which):
        with patch.object(sys, "version_info", (3, 9, 0)), patch.dict(sys.modules, tomllib=None):
            with self.assertRaisesRegex(SystemExit, r"requires Python 3\.11\+"):
                runpy.run_path(str(cli))
        self.assertEqual([call.args[0] for call in which.call_args_list],
                         ["python3.11", "python3.12", "python3.13", "python3.14"])

    def test_versioned_python_fallback(self):
        with (patch.object(sys, "version_info", (3, 9, 0)),
              patch.object(sys, "argv", [str(cli), "create", "my app"]),
              patch("shutil.which", side_effect=[None, sys.executable]),
              patch("os.execv", side_effect=SystemExit) as execute,
              self.assertRaises(SystemExit)):
            runpy.run_path(str(cli), run_name="__main__")
        execute.assert_called_once_with(sys.executable, [sys.executable, str(cli), "create", "my app"])


class Management(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name).resolve() / "my-application"
        self.command("create", self.root, "--name", "MyApp")
        self.path = self.root / "ladybyte.toml"

    def command(self, *args, fail=False):
        result = subprocess.run([sys.executable, cli, *args], cwd=self.root if self.root.exists() else None,
                                capture_output=True, text=True)
        self.assertEqual(result.returncode != 0, fail, result.stderr)
        return result.stdout

    def data(self):
        return tomllib.loads(self.path.read_text())

    def test_platforms(self):
        self.assertEqual(self.data()["application"]["target"], "MyApp")
        self.assertEqual(self.data()["platforms"]["enabled"], [api["HOST"]])
        self.path.write_text("# project\n" + self.path.read_text().replace("enabled = []", "enabled = [] # kept"))
        self.command("add", "--platforms", "windows,mac,linux", "android", "ios,web")
        self.assertCountEqual(self.data()["platforms"]["enabled"], api["PLATFORMS"])
        wrapper = self.root / "platforms/android"
        for relative in ("gradlew", "gradlew.bat", "gradle/wrapper/gradle-wrapper.jar", "gradle/wrapper/gradle-wrapper.properties"):
            self.assertEqual((wrapper / relative).read_bytes(),
                             (cli.parent / "platforms/android" / relative).read_bytes())
        if os.name != "nt":
            self.assertTrue(os.access(wrapper / "gradlew", os.X_OK))
        custom = self.root / "platforms/android/build.gradle.kts"
        custom.write_text("// edited")
        shared = self.root / "ui/App.lbx"
        shared.write_text("// preserved")
        self.command("remove", "--platform", "android,web")
        self.command("build", "--web", fail=True)
        self.command("add", "--platform", "android", "web")
        self.assertEqual(custom.read_text(), "// edited")
        self.assertEqual(shared.read_text(), "// preserved")
        self.assertIn("Already", self.command("add", "--platform", "web"))
        self.assertIn("# kept", self.path.read_text())
        self.assertTrue(self.path.read_text().startswith("# project"))
        for target in ("ios", "android"):
            self.command("package", "--platform", target, fail=True)
        self.command("remove", "--platforms", *api["PLATFORMS"])
        self.assertEqual(self.data()["platforms"]["enabled"], [])
        self.command("configure", fail=True)

    def test_multiline(self):
        self.path.write_text(self.path.read_text().replace("enabled = []", 'enabled = [\n "i18n", # keep me\n]'))
        self.command("add", "--features", "l10n")
        self.assertIn("# keep me", self.path.read_text())
        self.assertEqual(self.data()["features"]["enabled"], ["i18n", "l10n"])

    def test_features(self):
        self.command("add", "--features", "l10n")
        self.assertEqual(self.data()["features"]["enabled"], ["i18n", "l10n"])
        po = self.root / "locales/application/en-US.po"
        po.write_text("custom")
        self.command("remove", "--features", "i18n", fail=True)
        self.command("remove", "--features", "l10n")
        self.assertEqual(self.data()["features"]["enabled"], ["i18n"])
        self.command("add", "--features", "i18n,l10n")
        self.command("remove", "--features", "i18n", "l10n")
        self.assertEqual(po.read_text(), "custom")

    def test_legacy(self):
        self.path.write_text(self.path.read_text().split("[platforms]")[0].replace(
            "[localization]", "[localization]\nenabled = false # legacy"))
        self.command("add", "--features", "l10n")
        self.assertIn("enabled = true # legacy", self.path.read_text())
        self.command("remove", "--features", "l10n,i18n")
        self.assertFalse(self.data()["localization"]["enabled"])

    def test_atomic_failure(self):
        before = self.path.read_bytes()
        for bad in ("web,", "web,web", "web,no", ""):
            self.command("add", "--platforms", "android", bad, fail=True)
        self.command("add", "--platform", "ios", "--features", "unknown", fail=True)
        self.command("build", "--platform", "linux", "--web", fail=True)
        self.command("create", "Other", "--id", "bad/id", fail=True)
        with patch.object(sys, "argv", ["ladybyte", "add", "--manifest", str(self.path),
                                        "--platform", "ios,android", "--features", "l10n"]):
            with patch.object(Path, "replace", side_effect=OSError("cannot publish")):
                with self.assertRaisesRegex(OSError, "cannot publish"):
                    api["main"]()
        self.assertFalse((self.root / "platforms").exists())
        self.assertFalse(list(self.root.rglob("*.po")))
        self.assertEqual(self.path.read_bytes(), before)

    def test_symlinks(self):
        before = self.path.read_bytes()
        try:
            (self.root / "platforms").symlink_to(self.root.parent, target_is_directory=True)
        except OSError as error:
            self.skipTest(str(error))
        self.command("add", "--platform", "android", fail=True)
        (self.root / "build" / api["HOST"]).symlink_to(self.root.parent, target_is_directory=True)
        self.command("clean", fail=True)
        self.assertEqual(self.path.read_bytes(), before)


if __name__ == "__main__":
    unittest.main()
