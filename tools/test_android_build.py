"""Build the same LBX and imperative UI used by the desktop backend.

Requires a real installed host SDK, Android SDK/NDK, JDK and the Android
text stack host prerequisites. Meson and Gradle are provisioned by the CLI. Does not launch an emulator or certify rendering.
"""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

import android

FIXTURES = ("basic_form", "text_form", "range_form", "toggle_form", "selection_form")


def prepare_fixture(root):
    tests = Path(__file__).resolve().parents[1] / "modules/ui/tests"
    for fixture in FIXTURES:
        shutil.copyfile(tests / (fixture + ".lbxh"), root / "ui" / (fixture + ".lbxh"))
    includes = "\n".join(f'#include "{name}.lbxh"' for name in FIXTURES)
    (root / "ui/SharedProbe.cpp").write_text('''#include <string>
namespace project_AndroidProbe { std::string sourceProbe() { return "UI source"; } }
''', encoding="utf-8")
    (root / "ui/App.lbx").write_text(f'''#ifndef __EMSCRIPTEN__
#include "application.h"
#endif
{includes}
@style "app://styles/main.css";

namespace project_AndroidProbe {{
  std::string sourceProbe();
  ladybyte::ui::declarative::Description content() {{
    using namespace ladybyte::ui::declarative;
    return <Panel class="workspace">
      <Label>{{sourceProbe()}}</Label>
      <Component<BasicForm> />
      <Component<TextForm> />
      <Component<RangeForm> />
      <Component<ToggleForm> />
      <Component<SelectionForm> />
      <Image source="app://images/background.png" alt="Cover" />
    </Panel>;
  }}
#ifndef __EMSCRIPTEN__
  void mountApplication(ladybyte::ui::Context& context) {{
    ladybyte::ui::declarative::setContent(context, content());
  }}
#endif
}}
''', encoding="utf-8")
    # Keep both the imperative and the LBX entry points in one consumer.
    application = root / "src/application.cpp"
    code = application.read_text()
    code = code.replace('#include "application.h"', '#include "application.h"\n#include <ladybyte/ui.h>\n#include <ladybyte/platform/file.h>\n#include <cstdlib>\n#include <stdexcept>')
    code = code.replace('    mountApplication(context);', '''    const auto files = ladybyte::platform::files::File::directory(
      ladybyte::platform::files::Directory::Temporary);
    if (!files || !files->path().is_absolute()) throw std::runtime_error("Missing Android sandbox");
    if (std::getenv("LADYBYTE_TEST_IMPERATIVE")) {
      using namespace ladybyte::ui;
      auto& panel = context.createElement<Panel>(Orientation::Vertical, 8);
      panel.createElement<Label>("Android shared UI");
      panel.createElement<Button>("Play");
      panel.createElement<TextInput>().setPlaceholder("Username");
      panel.createElement<ProgressBar>().setValue(0);
      panel.createElement<CheckBox>().setChecked(true);
      panel.createElement<ComboBox>().setItems({"One", "Two"});
      panel.createElement<Image>().setSource("app://images/background.png");
    } else {
      mountApplication(context);
    }''')
    application.write_text(code, encoding="utf-8")


def legacy_cmake(root):
    # Models existing SDL applications created before the Android template
    # knew about source SDK registration. The installed helper must perform
    # the complete setup itself; do not predefine or mock framework targets.
    (root / "CMakeLists.txt").write_text('''cmake_minimum_required(VERSION 4.0)
project(AndroidProbe LANGUAGES C CXX)
include("${LADYBYTE_SOURCE_DIR}/cmake/LadybyteProject.cmake")
add_library(AndroidProbe SHARED src/application.cpp)
ladybyte_configure_project(TARGET AndroidProbe MANIFEST ladybyte.toml)
''', encoding="utf-8")


def exercise(cli, root, abis, legacy=False):
    def run(*args):
        subprocess.run([cli, *args], cwd=root, check=True)

    run("init", "--name", "AndroidProbe")
    run("add", "--platforms", "android,web")
    prepare_fixture(root)
    if legacy:
        legacy_cmake(root)
    options = [value for abi in abis for value in ("--abi", abi)]
    run("build", "--platform", "android", "--config", "Release", *options)
    apk = root / "build/android/Release/AndroidProbe.apk"
    android.verify_apk(apk, abis)
    print("Native Android shared UI APK verified:", ", ".join(abis))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cli", type=Path)
    parser.add_argument("--abi", choices=android.ABIS, action="append")
    parser.add_argument("--legacy-cmake", action="store_true",
                        help="Exercise an older project without explicit Android framework setup")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="Ladybyte-Android-") as work:
        exercise(str(args.cli.resolve()), Path(work).resolve(), android.selected_abis(args.abi), args.legacy_cmake)
