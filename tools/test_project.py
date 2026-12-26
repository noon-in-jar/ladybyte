"""Generate and run a real project with the engine checkout as a subdirectory."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

engine = Path(__file__).resolve().parents[1]
cli = [sys.executable, engine / "tools/ladybyte"]


def run(*args, fail=False, cwd=None):
    result = subprocess.run(args, cwd=cwd, text=True, stdout=subprocess.PIPE)
    if bool(result.returncode) != fail:
        raise RuntimeError(f"{args} returned {result.returncode}\n{result.stdout}")
    return result.stdout


def exercise(root, options):
    project = root / "Sample"
    run(*cli, "new", project)
    manifest = project / "ladybyte.toml"
    original = manifest.read_text()
    run(*cli, "init", cwd=project, fail=True)
    assert manifest.read_text() == original
    for bad in ['type = "game"', 'type = 1', 'type = "plugin"']:
        manifest.write_text(original.replace('type = "application"', bad))
        run(*cli, "manifest", "--manifest", manifest, fail=True)
    manifest.write_text(original.replace('"ui"', '"views"').replace("ui/App", "views/App")
                        .replace('[paths]', '[paths]\ngenerated = "gen"'))
    run(*cli, "manifest", "--manifest", manifest, fail=True)
    (project / "ui").rename(project / "views")
    data = json.loads(run(*cli, "manifest", "--manifest", manifest, cwd=root))
    assert data["lbx"] == str(project / "views/App.lbx")
    library = project / "Widgets"
    run(*cli, "new", library, "--template", "library")
    with (project / "CMakeLists.txt").open("a") as out:
        out.write("""
add_subdirectory(Widgets)
if(NOT BUILD_TESTING OR TARGET Catch2::Catch2 OR TARGET ladybyte-resource-tests)
    message(FATAL_ERROR "Ladybyte must leave consumer tests enabled and its own tests disabled")
endif()
""")
    css = project / "resources/styles/main.css"
    (project / "resources/shaders/unused").write_bytes(b"unused")
    with css.open("a") as out:
        out.write(".unmatched { background-image: url(app://shaders/unused); }\n")
        if options.font:
            shutil.copyfile(options.font, project / "resources/fonts/test.ttf")
            out.write('@font-face { font-family: Demo; src: url("../fonts/test.ttf") format("truetype"); }\n'
                      'label { font-family: Demo; }\n')
    main = project / "src/main.cpp"
    checks = """
    if (!manager.mounted("images") || !manager.mounted("icons") || manager.mounted("shaders")) return 2;
    using resources::ResourceState;
    for (auto uri : {"app://images/background.png", "builtin://icons/mark.png"})
      if (manager.state(uri, typeid(graphics::ImageData)) != ResourceState::Ready) return 3;
"""
    if options.font:
        checks += '    if (manager.state("app://fonts/test.ttf", typeid(assets::Font)) != ResourceState::Ready) return 4;\n'
    main.write_text(main.read_text().replace('    std::cout', checks + '    std::cout'))
    build = project / "build" / {"win32":"windows", "darwin":"mac", "linux":"linux"}[sys.platform] / "Debug"
    args = ["cmake", "-S", project, "-B", build, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Debug",
            "-DBUILD_TESTING=ON", f"-DLADYBYTE_SOURCE_DIR={engine}"]
    if os.getenv("LADYBYTE_LBX_SOURCE_DIR"):
        args.append("-DLADYBYTE_LBX_SOURCE_DIR=" + os.environ["LADYBYTE_LBX_SOURCE_DIR"])
    if options.glm:
        args.append(f"-DFETCHCONTENT_SOURCE_DIR_GLM={options.glm}")
    run(*args)
    run("cmake", "--build", build)
    assert any((build / "gen").rglob("views/App.lbx.cc"))
    run(*cli, "check", cwd=project)
    binary = "Sample.exe" if os.name == "nt" else "Sample"
    assert "loose" in run(build / binary, "--smoke", cwd=root)
    assert not (build / "resources/audio.lbp").exists()
    timestamp = (build / binary).stat().st_mtime_ns
    with css.open("a") as out:
        out.write("label { color: #123; }\n")
    assert "styles built" in run("cmake", "--build", build)
    assert timestamp == (build / binary).stat().st_mtime_ns
    for mode in ("external", "embedded"):
        if mode == "embedded":
            config = project / "resources.toml"
            text = config.read_text().replace("[[package]]", "[[package]]\nembed = true")
            config.write_text(text.replace('include = ["icons/**"]\nembed = true', 'include = ["icons/**"]'))
            run("cmake", "--build", build)
        dist = root / mode
        run("cmake", "--install", build, "--prefix", dist)
        assert (dist / "bin/resources/styles.lbp").exists() == (mode == "external")
        assert "packaged" in run(dist / "bin" / binary, "--smoke", cwd=root)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--glm")
    parser.add_argument("--font")
    with tempfile.TemporaryDirectory() as temp:
        os.environ.update(SDL_VIDEODRIVER="dummy", XDG_DATA_HOME=temp, CMAKE_BUILD_PARALLEL_LEVEL="5")
        exercise(Path(temp), parser.parse_args())
