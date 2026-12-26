"""Exercise the public CLI and host compiler in an isolated application."""
import argparse
import json
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tempfile

tests = Path(__file__).resolve().parent
engine = tests.parents[2]
cli = engine / "tools/ladybyte"


def run(*args, fail=False, env=None):
    result = subprocess.run(args, text=True, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, env=env)
    if bool(result.returncode) != fail:
        raise RuntimeError(result.stdout)
    return result.stdout


def exercise(project, options):
    starter = project.with_name("starter")
    run(sys.executable, cli, "create", starter, "--name", "Starter")
    generated = starter / "ladybyte.toml"
    run(sys.executable, cli, "add", "--platform", "web", "--manifest", generated)
    run(sys.executable, cli, "check", "--platform", "web", "--manifest", generated)
    generated_site = starter / "build/web/Debug/site"
    assert (generated_site / "app.wasm").read_bytes().startswith(b"\0asm")
    if options.browser:
        print(run("node", tests / "browser.mjs", options.browser, generated_site, "starter"))

    # Keep the richer example for conditional lowering and incremental probes.
    shutil.copytree(engine / "examples/web", project, ignore=shutil.ignore_patterns("build"))
    manifest = project / "ladybyte.toml"
    command = [sys.executable, cli, "build", "--web", "--manifest", manifest]
    assert "Activate Emscripten" in run(*command, fail=True,
        env={**os.environ, "EMSDK": "", "EMSCRIPTEN_TOOLCHAIN_FILE": "", "PATH": ""})
    probe = project / "ui/Probe.lbxh"
    shutil.copyfile(tests / probe.name, probe)
    with (project / "ui/App.lbx").open("a") as out:
        out.write('\n#include "Probe.lbxh"\n')
    resources = project / "resources"
    png = runpy.run_path(str(cli))["png"]
    (resources / "dot.png").write_bytes(png((1, 2, 3)))
    with (project / "resources.toml").open("a") as out:
        out.write('\n[[package]]\nname="icons"\nmount="builtin://"\ninclude=["*.png"]\n')
        if options.font:
            shutil.copyfile(options.font, resources / "test.ttf")
            out.write('\n[[package]]\nname="fonts"\ninclude=["*.ttf"]\n')
    if options.font:
        with (resources / "web.css").open("a") as out:
            out.write('@font-face { font-family: Fixture; src: url("test.ttf") } .title {font-family: Fixture}')
    (resources / "probe.css").write_text('.private { border: 3px solid red }')
    compiler = os.environ.get("LBX_HOST_COMPILER", "lbxc")
    def lower():
        return run(compiler, probe, "--profile", "ladybyte")
    golden = lower()
    assert golden == lower() and "withStyles(" in golden and "bindEnabled(" in golden
    assert "<img src=x" in golden and "Probe.lbxh" in golden
    bad = project / "bad.lbx"
    for markup in ('<Button id="a" id="b"/>', '<Panel></Button>', '<Label bind:unknown={x}/>'):
        bad.write_text("auto x = " + markup + ";")
        assert "bad.lbx" in run(compiler, bad, "--profile", "ladybyte", fail=True)
    run(*command)
    build = project / "build/web/Debug"
    site = build / "site"
    database = (build / "compile_commands.json").read_text().lower()
    assert "app.lbx.cc" in database and "wasm-exceptions" in database
    assert not any(token in database for token in ("sdl3", "pango", "modules/drawing"))
    stamp = (site / "app.wasm").stat().st_mtime_ns
    run(*command)
    assert (site / "app.wasm").stat().st_mtime_ns == stamp
    (resources / "dot.png").write_bytes(png((7, 8, 9)))
    (resources / "layout.css").write_text((resources / "layout.css").read_text() + "\n#probe { padding: 3px }")
    before = json.loads((site / "resources.json").read_text())
    run(*command)
    after = json.loads((site / "resources.json").read_text())
    assert before["images"] != after["images"] and before["css"] != after["css"]
    assert (site / "app.wasm").stat().st_mtime_ns == stamp
    original = probe.read_text(encoding="utf8")
    probe.write_text(original + '\n#if 1\nauto bad = <Button unsupportedFeature={1}/>;\n#endif\n', encoding="utf8")
    error = run(*command, fail=True)
    assert "Probe.lbxh:" in error and "unsupportedFeature" in error, error
    probe.write_text(original, encoding="utf8")
    run(*command)
    run(sys.executable, cli, "clean", "--web", "--manifest", manifest)
    assert not (site / "app.wasm").exists()
    run(*command)
    assert (site / "app.wasm").is_file()
    if options.browser:
        print(run("node", tests / "browser.mjs", options.browser, site, "probe",
                  "font" if options.font else ""))
    print("Web CLI, diagnostics, host generation and incremental builds passed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--browser", type=Path)
    parser.add_argument("--font", type=Path, help="Local TTF test fixture")
    with tempfile.TemporaryDirectory() as work:
        exercise(Path(work) / "Counter", parser.parse_args())
