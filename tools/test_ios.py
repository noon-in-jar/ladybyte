"""Build the generated UIKit app from an installed SDK on a Mac with Xcode."""
import os
from pathlib import Path
import plistlib
import shutil
import subprocess
import sys
import tempfile


def exercise(cli, root):
    env = dict(os.environ, LDFLAGS="-lmissing_macos_host_library")

    def run(*args, fail=False):
        result = subprocess.run([cli, *args], cwd=root, env=env, text=True, stderr=subprocess.PIPE)
        assert (result.returncode != 0) == fail, result.stderr
        return result.stderr

    run("init", "--name", "NativeProbe")
    run("add", "--platform", "ios")
    # Compile a keyed, reactive LBX tree and the same imperative widgets.
    fixtures = Path(__file__).resolve().parents[1] / "modules/ui/tests"
    for fixture in ("basic_form.lbxh", "toggle_form.lbxh", "text_form.lbxh", "range_form.lbxh", "selection_form.lbxh"):
        shutil.copyfile(fixtures / fixture, root / "ui" / fixture)
    (root / "ui/App.lbx").write_text('''#include "application.h"
#include "basic_form.lbxh"
#include "toggle_form.lbxh"
#include "text_form.lbxh"
#include "range_form.lbxh"
#include "selection_form.lbxh"
#include "components/Badge.lbxh"
#include <ladybyte/ui.h>
#include <ladybyte/platform/file.h>
#include <cstdlib>
#include <stdexcept>

namespace project_NativeProbe {
  void mountApplication(ladybyte::ui::Context& context) {
    // Force the installed ios-files target and public headers to compile/link.
    const auto files = ladybyte::platform::files::File::directory(
      ladybyte::platform::files::Directory::Temporary);
    if (!files || !files->path().is_absolute()) throw std::runtime_error("Missing iOS sandbox");

    if (std::getenv("LADYBYTE_TEST_IMPERATIVE")) {
      using namespace ladybyte::ui;
      auto& panel = context.createElement<Panel>(Orientation::Horizontal, 8);
      panel.setCss("background:#EDEBDD; padding:8px; gap:4px");
      panel.createElement<Label>("Ready").setCss("font-weight:bold; color:#810100; border:1px solid currentColor; border-radius:4px");
      auto& bar = panel.createElement<Toolbar>();
      bar.createElement<Button>("Play");
      bar.createElement<CheckBox>("Remember", true);
      bar.createElement<RadioButton>("Left", true);
      bar.createElement<RadioButton>("Right");
      bar.createElement<Switch>("Power", true);
      auto& name = panel.createElement<TextInput>();
      name.setPlaceholder("Username");
      name.setMaxLength(30);
      name.setValue("Ada");
      auto& notes = panel.createElement<TextArea>();
      notes.setWrap(true);
      notes.setValue("Notes");
      auto& slider = panel.createElement<Slider>();
      slider.setRange(-10,90,5);
      slider.setValue(25);
      auto& progress = panel.createElement<ProgressBar>();
      progress.setRange(-10,90);
      progress.setValue(-10);
      panel.createElement<Separator>();
      panel.createElement<SpinBox>().setRange(-10,10,0.5);
      panel.createElement<ComboBox>(std::vector<std::string>{"Mic", "Line"}).setSelectedIndex(0);
      panel.createElement<Select>(std::vector<std::string>{"Mono", "Stereo"});
      panel.createElement<Image>().setSource("app://images/background.png");
    } else if (std::getenv("LADYBYTE_TEST_DROPDOWN")) {
      using namespace ladybyte::ui::declarative;
      std::vector<std::string> choices;
      for (int i = 0; i < 25000; ++i) choices.push_back("Item " + std::to_string(i));
      setContent(context, <Panel>
        <Component<SelectionForm> />
        <ComboBox id="large_combo" items={std::move(choices)} selectedIndex={24999}/>
        <Label id="large_below">Below large dropdown</Label>
      </Panel>);
    } else {
      using namespace ladybyte::ui::declarative;
      setContent(context, <Panel css="background:#EDEBDD; padding:8px; gap:4px">
        {Badge()}<Toolbar><Button css="color:#810100; border:1px solid currentColor; border-radius:4px">Play</Button><CheckBox>Remember</CheckBox></Toolbar>
        <Component<BasicForm> /><Component<ToggleForm> /><Component<TextForm> />
        <Component<RangeForm> /><Component<SelectionForm> />
        <Image source="app://images/background.png" alt="Cover" /></Panel>);
    }
  }
}
''', encoding="utf-8")
    run("configure", "--platform", "ios")
    cache = root / "build/ios/Debug/CMakeCache.txt"
    assert env["LDFLAGS"] not in cache.read_text()
    # Simulate a build directory configured by the previous CLI.
    text = cache.read_text()
    for kind in ("EXE", "SHARED", "MODULE"):
        key = f"CMAKE_{kind}_LINKER_FLAGS:STRING="
        assert key in text
        text = text.replace(key, key + env["LDFLAGS"] + " ")
    cache.write_text(text)
    run("build", "--platform", "ios")
    assert env["LDFLAGS"] not in cache.read_text()
    simulator = root / "build/ios/Debug/NativeProbe.app"
    info = plistlib.loads((simulator / "Info.plist").read_bytes())
    assert info["CFBundleIdentifier"] == "com.example.nativeprobe"
    assert "UIApplicationSceneManifest" in info
    assets = plistlib.loads((simulator / "LadybyteAssets.plist").read_bytes())
    for uri in ("app://images/background.png", "builtin://icons/mark.png"):
        assert (simulator / assets[uri]).read_bytes() == (root / "resources" / uri.split("://")[1]).read_bytes()
    for path in ("styles/main.css", "styles/themes/light.css", "styles/components/badge.css"):
        assert (simulator / assets["app://" + path]).read_text() == (root / "resources" / path).read_text()
    assert plistlib.loads((simulator / "LadybyteStyleSheets.plist").read_bytes()) == ["app://styles/main.css"]
    subprocess.run(["codesign", "--verify", simulator], check=True)
    run("build", "--platform", "ios", "--device")
    # otool can print either platform names or Mach-O platform numbers.
    device = simulator.parent / "device" / simulator.name
    for path, expected in [(simulator, {"platform IOSSIMULATOR", "platform 7"}),
                           (device, {"platform IOS", "platform 2"})]:
        output = subprocess.check_output(["otool", "-l", path / "NativeProbe"], text=True)
        assert expected.intersection(line.strip() for line in output.splitlines()), output
    assert "deployment" in run("run", "--platform", "ios", "--device", fail=True)
    run("clean", "--platform", "ios")
    assert not (simulator / "NativeProbe").exists()

    # Build the same project with a pure imperative entry, without LBX.
    manifest = root / "ladybyte.toml"
    manifest.write_text(manifest.read_text().replace('entry = "ui/App.lbx"\n', ''), encoding="utf-8")
    (root / "ui/App.lbx").unlink()
    (root / "ui/basic_form.lbxh").unlink()
    (root / "ui/toggle_form.lbxh").unlink()
    (root / "ui/text_form.lbxh").unlink()
    (root / "ui/range_form.lbxh").unlink()
    (root / "ui/selection_form.lbxh").unlink()
    (root / "ui/components/Badge.lbxh").unlink()
    (root / "ui/imperative.cpp").write_text('''#include "application.h"
#include <ladybyte/ui.h>
namespace project_NativeProbe {
  void mountApplication(ladybyte::ui::Context& context) {
    using namespace ladybyte::ui;
    auto& panel = context.createElement<Panel>(Orientation::Vertical, 8);
    panel.setCss("background:#EDEBDD; padding:12px; gap:8px");
    auto& bar = panel.createElement<Toolbar>();
    bar.createElement<Button>("Pure C++");
    bar.createElement<CheckBox>("Remember");
    auto& left = bar.createElement<RadioButton>("Left", true);
    auto& right = bar.createElement<RadioButton>("Right");
    left.setGroup("channel");
    right.setGroup("channel");
    bar.createElement<Switch>("Power", true);
    auto& field = panel.createElement<TextInput>();
    field.setPassword(true);
    field.setPlaceholder("Password");
    auto& notes = panel.createElement<TextArea>();
    notes.setAcceptTab(true);
    notes.setAcceptEnter(false);
    notes.setValue("Notes");
    auto& slider = panel.createElement<Slider>();
    slider.setRange(-10,90,5);
    slider.setValue(25);
    auto& progress = panel.createElement<ProgressBar>();
    progress.setRange(-10,90);
    progress.setValue(-10);
    panel.createElement<Separator>();
    panel.createElement<SpinBox>().setRange(-10,10,0.5);
    panel.createElement<ComboBox>(std::vector<std::string>{"Mic", "Line"}).setSelectedIndex(1);
    panel.createElement<Select>(std::vector<std::string>{"Mono", "Stereo"});
    panel.createElement<Image>().setSource("builtin://icons/mark.png");
  }
}
''', encoding="utf-8")
    run("check", "--platform", "ios")
    assert (simulator / "NativeProbe").is_file()


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="Ladybyte-iOS-") as work:
        exercise(Path(sys.argv[1]).resolve(), Path(work).resolve())
