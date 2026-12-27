"""Generate two test PNGs and package through the real Web resource bundler."""
import runpy
import sys
import tempfile
from pathlib import Path

web = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(web))
from bundle import package

png = runpy.run_path(str(web.parents[1] / "tools/ladybyte"))["png"]
with tempfile.TemporaryDirectory() as work:
    root = Path(work) / "resources"
    (root / "app/images").mkdir(parents=True)
    (root / "builtin/images").mkdir(parents=True)
    (root / "app/images/cover.png").write_bytes(png((129, 1, 0)))
    (root / "builtin/images/second.png").write_bytes(png((27, 23, 23)))
    (root / "app/images/wide.png").write_bytes(png((210, 80, 48)))
    (root / "app/images/tall.png").write_bytes(png((42, 110, 75)))
    (root / "app/images/retina.png").write_bytes(png((69, 59, 120)))
    config = Path(work) / "resources.toml"
    config.write_text("""
[resources]
root = "resources"
[[package]]
name = "app"
mount = "app://"
include = ["app/**"]
strip_prefix = "app"
[[package]]
name = "builtin"
mount = "builtin://"
include = ["builtin/**"]
strip_prefix = "builtin"
""", encoding="utf-8")
    package(config, root, Path(sys.argv[1]))
