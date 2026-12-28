"""Regression tests for private provisioning and Android CLI tool routing."""
import hashlib
import io
import os
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import android
import android_deps
import android_host_tools as tools


class HostTools(unittest.TestCase):
    def test_platform_packages(self):
        for host in (("darwin", "arm64"), ("darwin", "x86_64"), ("linux", "x86_64"),
                     ("linux", "arm64"), ("win32", "x86_64"), ("win32", "arm64")):
            name, digest = tools.NINJA_PACKAGES[host]
            self.assertTrue(name.endswith(".zip"))
            self.assertRegex(digest, r"^[0-9a-f]{64}$")
        with patch.object(tools.platform, "machine", return_value="AMD64"):
            self.assertEqual(tools.host_machine()[1], "x86_64")
        with patch.object(tools.platform, "machine", return_value="aarch64"):
            self.assertEqual(tools.host_machine()[1], "arm64")

    def test_private_path_only_and_external_dependencies(self):
        with tempfile.TemporaryDirectory() as work:
            base = Path(work)
            env = {"PATH": str(base / "original")}
            original = env.copy()
            paths = tuple(base / name / name for name in ("ninja", "pkg-config", "gperf"))
            with patch.object(tools.shutil, "which", return_value=None), \
                 patch.object(tools, "ninja_tool", return_value=paths[0]) as ninja, \
                 patch.object(tools, "pkgconf_tool", return_value=paths[1]) as pkgconf, \
                 patch.object(tools, "gperf_tool", return_value=paths[2]) as gperf:
                n, p, child = tools.host_tools(base, environment=env)
                self.assertEqual((n, p), paths[:2])
                self.assertEqual(child["NINJA"], str(n))
                self.assertEqual(child["PATH"].split(os.pathsep),
                                 [str(x.parent) for x in reversed(paths)] + [env["PATH"]])
                self.assertEqual(env, original)
                ninja.assert_called_once()
                pkgconf.assert_called_once()
                gperf.assert_called_once()
                gperf.reset_mock()
                tools.host_tools(base, require_gperf=False, environment=env)
                gperf.assert_not_called()

    def test_path_tools_are_reused(self):
        with tempfile.TemporaryDirectory() as work:
            base = Path(work)
            with patch.object(tools.shutil, "which", side_effect=lambda n, **_: str(base/n)), \
                 patch.object(tools, "download", side_effect=AssertionError("unexpected download")):
                ninja, pkg, child = tools.host_tools(base, environment={"PATH": str(base)})
                self.assertEqual(ninja, base/"ninja")
                self.assertEqual(pkg, base/"pkg-config")
                self.assertEqual(child["PATH"], str(base))
                self.assertFalse((base/"host-tools").exists())

    def test_checksum_rejects_bad_download(self):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work)/"archive"
            with patch.object(tools.shutil, "which", return_value=None), \
                 patch.object(tools, "urlopen", return_value=io.BytesIO(b"archive")):
                tools.download("https://example.invalid/tool", hashlib.sha256(b"archive").hexdigest(), path)
                self.assertEqual(path.read_bytes(), b"archive")
            with patch.object(tools.shutil, "which", return_value=None), \
                 patch.object(tools, "urlopen", return_value=io.BytesIO(b"wrong")):
                with self.assertRaisesRegex(ValueError, "SHA-256"):
                    tools.download("https://example.invalid/tool", hashlib.sha256(b"archive").hexdigest(), path)

    def test_atomic_cache_reuse(self):
        with tempfile.TemporaryDirectory() as work:
            cache = Path(work)
            def build(_, staging):
                (staging/"ninja").write_text("fixture")
            with patch.object(tools.subprocess, "run") as run:
                path = tools.ensure_tool(cache, "ninja-test", "ninja", build, {})
                self.assertEqual(path.read_text(), "fixture")
                run.assert_called_once()
                self.assertEqual(tools.ensure_tool(cache, "ninja-test", "ninja", None, {}), path)
            def fail(_, staging):
                (staging/"gperf").touch()
                raise ValueError("failed")
            with self.assertRaisesRegex(ValueError, "failed"):
                tools.ensure_tool(cache, "gperf-test", "gperf", fail, {})
            self.assertFalse((cache/"gperf-test").exists())
            self.assertEqual(list(cache.iterdir()), [cache/"ninja-test"])

    def test_android_configure_routes_managed_tools(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            build = root/"build/android/Debug"
            deps = root/"deps"
            pc = deps/"arm64-v8a/lib/pkgconfig"
            pc.mkdir(parents=True)
            (pc/"pangocairo.pc").touch()
            sdk_source = root/"source"
            (sdk_source/"cmake").mkdir(parents=True)
            (sdk_source/"cmake/AndroidDependencies.cmake").touch()
            project = SimpleNamespace(kind="application", features=[], root=root,
                project={"id": "org.example.probe"}, target="Probe")
            ninja, pkg = root/"managed/ninja", root/"managed/pkg-config"
            child = {"PATH": str(ninja.parent), "NINJA": str(ninja)}
            ndk = root/"ndk"
            for override in (False, True):
                environment = {"LADYBYTE_SOURCE_DIR": str(sdk_source)}
                if override:
                    environment["LADYBYTE_ANDROID_DEPS_ROOT"] = str(deps)
                with patch.dict(os.environ, environment, clear=True), \
                     patch.object(android, "toolchain", return_value=(root/"sdk", ndk, (37, 0))), \
                     patch.object(android, "checked_tool", return_value=root/"tool"), \
                     patch.object(android, "lbx_functions", return_value=root/"helper"), \
                     patch.object(android, "sdl_source", return_value=root/"SDL3"), \
                     patch.object(android, "native_sources", return_value={"libuv": root/"uv", "zstd": root/"zstd"}) as sources, \
                     patch.object(tools, "host_tools", return_value=(ninja, pkg, child)) as host, \
                     patch.object(android_deps, "source_dependencies", return_value=deps) as text, \
                     patch.object(android.subprocess, "run") as run:
                    android.build_app(project, "configure", "Debug", build, None,
                                      root/"ladybyte.toml", ["arm64-v8a"], lambda _, path: path)
                    host.assert_called_once_with(build.parent/"dependencies", require_gperf=not override)
                    if override:
                        text.assert_not_called()
                    else:
                        text.assert_called_once_with(build.parent/"dependencies", ndk, ["arm64-v8a"], 28, pkg, child)
                    sources.assert_called_once_with(build.parent/"dependencies/native-sources", child)
                    run.assert_called_once()
                    self.assertIn(f"-DCMAKE_MAKE_PROGRAM={ninja}", run.call_args.args[0])
                    self.assertIn(f"-DPKG_CONFIG_EXECUTABLE={pkg}", run.call_args.args[0])
                    self.assertIn(f"-DFETCHCONTENT_SOURCE_DIR_LIBUV={root/'uv'}", run.call_args.args[0])
                    self.assertIn(f"-DFETCHCONTENT_SOURCE_DIR_ZSTD={root/'zstd'}", run.call_args.args[0])
                    self.assertEqual(run.call_args.kwargs["env"], child)


if __name__ == "__main__":
    unittest.main()
