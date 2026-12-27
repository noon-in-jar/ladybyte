"""Build the native AppKit starter on a Mac; --run opens it for visual testing."""
import argparse
from pathlib import Path
import plistlib
import subprocess
import tempfile


def prepare_fixture(root):
    # No authored colors/materials by default: native controls retain the
    # latest system design. A button can explicitly opt into authored CSS.
    (root / "resources/styles/main.css").write_text(".workspace { padding: 16px; gap: 8px; }\n", encoding="utf-8")
    (root / "ui/Shared.cpp").write_text('''#include <string>
namespace project_AppKitProbe { std::string caption() { return "Native AppKit controls"; } }
''', encoding="utf-8")
    (root / "ui/App.lbx").write_text('''#include "application.h"
#include <ladybyte/ui/declarative.h>
#include <array>
namespace project_AppKitProbe {
  std::string caption();
  struct Probe {
    ladybyte::ui::declarative::State<double> value{0.0}, quantity{2.5};
    ladybyte::ui::declarative::State<int> count{0}, spinEdits{0};
    ladybyte::ui::declarative::State<bool> check{false}, power{true}, reverse{false}, hide{false}, custom{false}, spinEnabled{true};
    ladybyte::ui::declarative::State<int> selected{0}, choice{-1}, submissions{0};
    ladybyte::ui::declarative::State<std::string> input{"Hello"}, notes{"Notes"}, password{"secret"};
    ladybyte::ui::Context* context;
    std::vector<std::string> options;
    explicit Probe(ladybyte::ui::Context* owner) : context(owner) {
      for (int i=0;i<25000;++i) options.push_back("Item " + std::to_string(i));
    }
    auto render() {
      using namespace ladybyte::ui::declarative;
      namespace u = ladybyte::ui;
      auto items = reverse.get() ? std::array{2,1} : std::array{1,2};
      return <Panel class="workspace">
        <Label>{caption()}</Label>
        <Label>{"Window " + std::to_string(int(context->viewportMetrics().size.width)) + " × " +
          std::to_string(int(context->viewportMetrics().size.height))}</Label>
        <Toolbar>
          <Button onClick={[this]{value.set(0);}}>Zero</Button>
          <Button onClick={[this]{value.set(100);}}>Full</Button>
          <Button onClick={[this]{custom.set(!custom.get());}}>Toggle authored CSS</Button>
        </Toolbar>
        <ProgressBar bind:value={value}/>
        <Slider range={u::Range{0,100,5}} bind:value={value}
          onChange={[this](const u::ValueChanged& e){value.set(e.value);}}/>
        <Label bind:text={value}/>
        <SpinBox id="quantity" range={u::Range{-10,10,0.5}} css="width:130px"
          bind:value={quantity} enabled={spinEnabled.get()}
          onChange={[this](const u::ValueChanged& e){quantity.set(e.value);spinEdits.set(spinEdits.get()+1);}}/>
        <Label>{ "SpinBox value " + std::to_string(quantity.get()) +
          " | edits " + std::to_string(spinEdits.get()) }</Label>
        <Toolbar>
          <Button onClick={[this]{quantity.set(2.5);}}>Reset silently</Button>
          <Button onClick={[this]{spinEnabled.set(!spinEnabled.get());}}>Toggle stepper</Button>
        </Toolbar>
        <Separator/>
        <CheckBox bind:checked={check} onChange={[this](const u::CheckedChanged& e){check.set(e.checked);}}>Remember</CheckBox>
        <Switch bind:checked={power} onChange={[this](const u::CheckedChanged& e){power.set(e.checked);}}>Power</Switch>
        <Toolbar>
          <RadioButton group="mode" checked={selected.get()==0} onChange={[this](const u::CheckedChanged& e){if(e.checked) selected.set(0);}}>Left</RadioButton>
          <RadioButton group="mode" checked={selected.get()==1} onChange={[this](const u::CheckedChanged& e){if(e.checked) selected.set(1);}}>Right</RadioButton>
        </Toolbar>
        <Toolbar visible={!hide.get()}>
          {ForEach(items,[this](int i){return <Button key={i} onClick={[this,i]{count.set(count.get()+i);}}>{std::to_string(i)}</Button>;})}
          <Label bind:text={count}/>
        </Toolbar>
        <Toolbar><Button onClick={[this]{reverse.set(!reverse.get());}}>Reorder</Button>
          <Button onClick={[this]{hide.set(!hide.get());}}>Show / hide</Button></Toolbar>
        <Button css={custom.get()?"background-color:#810100; color:white; border-radius:8px; padding:8px":""}>Native unless CSS authored</Button>
        <Separator/>
        <TextInput id="name_input" bind:value={input} placeholder="Name" maxLength={24}
          onSubmit={[this](const u::Submitted&){submissions.set(submissions.get()+1);}}/>
        <Label bind:text={input}/>
        <Label bind:text={submissions}/>
        <TextInput bind:value={password} password placeholder="Password"/>
        <TextArea bind:value={notes} placeholder="Notes" wrap css="height:100px"/>
        <ComboBox items={options} bind:selectedIndex={choice}
          onChange={[this](const u::SelectionChanged& event){choice.set(event.index);}}/>
        <Select items={std::vector<std::string>{"Mic","Line","音楽"}} selectedIndex={0}/>
        <Label bind:text={choice}/>
        <Image source="app://images/background.png" alt="Bundled image" css="width:40px;height:40px"/>
      </Panel>;
    }
  };
  void mountApplication(ladybyte::ui::Context& context) {
    ladybyte::ui::declarative::mount<Probe>(context, &context);
  }
}
''', encoding="utf-8")


def exercise(cli, root, launch):
    def run(*args):
        subprocess.run([cli, *args], cwd=root, check=True)

    run("init", "--name", "AppKitProbe")
    prepare_fixture(root)
    run("check", "--platform", "mac", "--backend", "appkit")
    bundle = root / "build/mac/Debug/appkit/AppKitProbe.app"
    info = plistlib.loads((bundle / "Contents/Info.plist").read_bytes())
    assert info["CFBundleIdentifier"] == "com.example.appkitprobe"
    resources = bundle / "Contents/Resources"
    assets = plistlib.loads((resources / "LadybyteAssets.plist").read_bytes())
    assert (resources / assets["app://images/background.png"]).read_bytes() == (root / "resources/images/background.png").read_bytes()
    assert plistlib.loads((resources / "LadybyteStyleSheets.plist").read_bytes()) == ["app://styles/main.css"]
    links = subprocess.check_output(["otool", "-L", bundle / "Contents/MacOS/AppKitProbe"], text=True)
    assert "AppKit.framework" in links and "SDL3" not in links
    if launch:
        run("run", "--platform", "mac", "--backend", "appkit")
    run("clean", "--platform", "mac", "--backend", "appkit")
    assert not (bundle / "Contents/MacOS/AppKitProbe").exists()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cli", type=Path)
    parser.add_argument("--run", action="store_true", help="Open the app and wait for it to close")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="Ladybyte-AppKit-") as work:
        exercise(str(args.cli.resolve()), Path(work).resolve(), args.run)
