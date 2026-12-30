// Test packaged selector feature queries through the actual DOM adapter.
import {spawnSync} from "node:child_process";
import {mkdtempSync,mkdirSync,readFileSync,writeFileSync,rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {fileURLToPath,pathToFileURL} from "node:url";
import assert from "node:assert/strict";
const browser=process.argv[2]||"chromium";
const workspace=mkdtempSync(join(tmpdir(),"ladybyte-selector-supports-"));
try {
  const resources=join(workspace,"resources"),config=join(workspace,"resources.toml"),site=join(workspace,"site");
  mkdirSync(resources);writeFileSync(config,'[resources]\nroot="resources"\n[[package]]\nname="app"\n');
  writeFileSync(join(resources,"positive.css"),'Panel#target{padding:9px}');
  writeFileSync(join(resources,"negative.css"),'Panel#target{padding:99px}');
  writeFileSync(join(resources,"main.css"),String.raw`
    @import "positive.css" supports(selector(Panel > Label));
    @import "negative.css" supports(selector(Panel:is(Label, NoSuchWidget)));
    Panel#target{color:red;width:19px;height:20px;--value:0}
    @supports selector(Body > Panel) and selector(CheckBox:checked) {
      Panel#target{color:green}
    }
    @supports selector(Panel:is(Label, :bogus)) {Panel#target{color:pink}}
    @supports not selector(Panel:where(Label, NoSuchWidget)) {
      Panel#target{width:37px}
    }
    @supports (selector(Panel:has(> Label)) and selector(Label:nth-child(2n of Button, Label))) or selector(NoSuchWidget) {
      Panel#target{height:41px}
    }
    @supports s\65 lector(P\61 nel > Label) {
      Panel#target{--value:23}
    }
    @supports selector(TextInput::placeholder) and selector(Strong) and selector(Label:lang(en, "fa")) {
      Panel#target{margin:12px}
    }
    @supports selector(Label::placeholder) or selector(Label, Button) {
      Panel#target{margin:99px}
    }
    @supports selector(Panel:is(Label, > Button)) {Panel#target{height:99px}}
    @supports (--probe: selector(NoSuchWidget)) {Panel#target{--literal:yes}}
    @supports unknown(selector(Panel)) {Panel#target{--unknown:bad}}
    @supports selector/**/(Panel) {Panel#target{--unknown:bad}}
  `);
  writeFileSync(join(resources,"scope.css"),`
    @supports selector(Panel > Label) {Label{color:blue}}
    @supports selector(Panel:is(Label, NoSuchWidget)) {Label{color:red}}
  `);
  const packed=spawnSync("python3",["-c",
    "import sys;sys.path.insert(0,sys.argv[1]);import bundle;from pathlib import Path;bundle.package(Path(sys.argv[2]),Path(sys.argv[3]),Path(sys.argv[4]),'app://main.css')",
    fileURLToPath(new URL("../",import.meta.url)),config,resources,site],{encoding:"utf8"});
  assert.equal(packed.status,0,packed.stderr);
  const data=JSON.parse(readFileSync(join(site,"resources.json"),"utf8"));
  const script=readFileSync(join(site,"dom.js"),"utf8").replace(/window\.ladybyte = mountLadybyte\([^\n]*\);/,"");
  const page=join(workspace,"test.html");
  writeFileSync(page,`<!doctype html><meta charset=utf-8><body>
    <div id="app"></div><p id="status"></p><output id="result">FAILED</output>
    <script>${script}</script>
    <script>
      const expect=(ok,message)=>{if(!ok){document.getElementById("result").textContent=message;throw Error(message)}};
      const root=document.querySelector("#app"),adapter=bridge(root,document.querySelector("#status"),${JSON.stringify(data)});
      adapter.apply(0,"start","",0);
      function node(id,type,name,parent){
        adapter.apply(id,"create","",type);adapter.apply(id,"id",name,0);adapter.apply(id,"place",String(parent),0);
        return document.getElementById(name);
      }
      const target=node(1,0,"target",0),scope=node(2,0,"scope-root",0),inside=node(3,2,"inside",2),outside=node(4,2,"outside",0);
      adapter.apply(2,"boundary","",1);adapter.apply(2,"scope","app://scope.css",0);adapter.apply(2,"finishScope","",0);
      const style=getComputedStyle(target);
      expect(style.paddingTop==="9px","selector import: "+style.paddingTop);
      expect(style.color==="rgb(0, 128, 0)","Body and checked feature: "+style.color);
      expect(style.width==="37px","strict forgiving-list feature: "+style.width);
      expect(style.height==="41px","nested relative and filtered nth feature: "+style.height);
      expect(style.getPropertyValue("--value").trim()==="23","escaped feature function");
      expect(style.marginTop==="12px","inline, language and pseudo feature: "+style.marginTop);
      expect(style.getPropertyValue("--literal").trim()==="yes","declaration containing selector() was rewritten");
      expect(style.getPropertyValue("--unknown").trim()==="","unknown or non-adjacent function activated");
      expect(getComputedStyle(inside).color==="rgb(0, 0, 255)","component stylesheet selector query");
      expect(getComputedStyle(outside).color!=="rgb(0, 0, 255)","component stylesheet escaped scope");
      document.getElementById("result").textContent="SELECTOR_SUPPORTS_PASSED";
    </script></body></html>`);
  const rendered=spawnSync(browser,["--headless=new","--disable-gpu",
    "--no-first-run","--disable-background-networking","--window-size=800,600",
    "--user-data-dir="+join(workspace,"profile"),"--dump-dom",pathToFileURL(page).href],
    {encoding:"utf8",timeout:30000,maxBuffer:2**20});
  assert.equal(rendered.status,0,rendered.stderr);
  assert.match(rendered.stdout,/<output id="result">SELECTOR_SUPPORTS_PASSED<\/output>/);
  console.log("Packaged selector conditions, strict false arms, import and scoped styles passed in Chromium");
} finally {rmSync(workspace,{recursive:true,force:true});}
