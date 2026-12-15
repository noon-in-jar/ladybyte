# Build Ladybook

From the repository root install Python 3.12, CMake 3.24+, Doxygen,
Graphviz (including `dot`) and Make on Unix. Use a virtual environment.

```sh
python3.12 -m venv docs/.venv
. docs/.venv/bin/activate
python -m pip install -r docs/requirements.txt
make -C docs html
python -m http.server 8000 --directory docs/_build/html
```

Open http://localhost:8000/. Use `make -C docs clean` to remove generated files.
On Windows use Command Prompt and run the following from the root.

```bat
py -3.12 -m venv docs\.venv
call docs\.venv\Scripts\activate.bat
python -m pip install -r docs\requirements.txt
docs\make.bat html
```

Both entry points regenerate XML, check Platform API coverage and build HTML.
Doxygen and Sphinx warnings fail the build. Platform examples use C++23.
Run `make -C docs api-check` for the inventory report alone. Branding and the licensed font come from `branding/`.
Reserve `_templates/` for Furo overrides. Keep generated output out of Git.

Select GitHub Actions as the repository's Pages source. Pull requests build
and compile only. Pushes to main also deploy the HTML artifact. Full Git
history lets the engine version script find release tags.
