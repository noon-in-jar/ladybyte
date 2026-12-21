"""Integration checks with real host tools, in a disposable source tree."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

engine = Path(__file__).resolve().parents[1]
os.environ["PATH"] = os.pathsep.join([*sys.argv[1:], os.environ["PATH"]])


def cli(*args, fail=False):
    result = subprocess.run([sys.executable, engine / "tools/ladybyte", "l10n", *args],
                            cwd=root, text=True, stdout=subprocess.PIPE)
    if bool(result.returncode) != fail:
        raise RuntimeError(f"{args} returned {result.returncode}\n{result.stdout}")
    return result.stdout


with tempfile.TemporaryDirectory() as work:
    root = Path(work) / "sample"
    shutil.copytree(engine / "examples/localization", root)
    folder = root / "locales/application"
    po = folder / "fa-IR.po"
    original = po.read_bytes()
    (root / "src/editor.cc").write_text('t.trd("editor", "Window");\n')
    cli("extract")
    pot = folder / "messages.pot"
    assert "ui/settings.lbxh:13" in pot.read_text()
    assert "Window" not in pot.read_text()
    mtime = pot.stat().st_mtime_ns
    cli("extract")
    assert pot.stat().st_mtime_ns == mtime
    cli("extract", "--domain", "editor")
    editor = root / "locales/editor/messages.pot"
    assert 'msgid "Window"' in editor.read_text() and "Settings" not in editor.read_text()
    assert po.read_bytes() == original
    cli("init", "--locale", "fr-FR")
    cli("init", "--locale", "fr-FR", fail=True)
    cli("update", "--locale", "fr-FR")
    cli("validate", "--strict", "--locale", "fr-FR", fail=True)
    assert json.loads(cli("status", "--json", "--locale", "fa-IR"))[0]["translated"] == 3
    for target in ["android", "windows", "macos", "ios", "linux", "portable"]:
        cli("compile", "--target", target)
        output = root / "build/localization" / target
        files = {f: f.stat().st_mtime_ns for f in output.rglob("*") if f.is_file()}
        assert files
        cli("compile", "--target", target)
        assert all(f.stat().st_mtime_ns == timestamp for f, timestamp in files.items())
    output = root / "build/localization"
    xml = ET.parse(output / "android/res/values-fa-rIR/application.xml")
    assert xml.find("string[@name='lb_cf1289a51c0d1a18']").text == '"تنظیمات"'
    assert "تنظیمات" in (output / "macos/fa-IR.lproj/application.strings").read_text()
    assert "تنظیمات" in (output / "windows/fa-IR/application.rc").read_text()
    po.write_bytes(original.replace(b'msgstr "{count', b'msgstr "{other'))
    cli("validate", "--locale", "fa-IR", fail=True)
    shutil.copyfile(engine / "modules/l10n/tests/fa.po", po)
    cli("compile", "--target", "android", fail=True)
    cli("compile", "--target", "linux")
    po.write_text("invalid catalog")
    cli("compile", fail=True)
