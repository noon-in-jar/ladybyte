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
  const runtimeHead=`
    Panel#target{--runtime-base:yes}
    @supports selector(Body > Panel) and selector(CheckBox:checked) {Panel#target{--runtime-body:yes}}
    @supports selector(Panel:is(Label, NoSuchWidget)) {Panel#target{--runtime-strict:bad}}
    @supports selector(Panel:is(Label, :bogus)) {Panel#target{--runtime-strict:bad}}
    @supports selector(Panel:is(Label, > Button)) {Panel#target{--runtime-strict:bad}}
    @supports selector(Label:nth-child(1 of Unknown)) {Panel#target{--runtime-strict:bad}}
    @supports selector(Panel:has(:has(Label))) {Panel#target{--runtime-strict:bad}}
    @supports selector(Label::placeholder) or selector(Strong::before) {Panel#target{--runtime-strict:bad}}
    @supports selector(Label, Button) or selector(Label:dir(auto)) or selector(Label:lang(123)) {Panel#target{--runtime-strict:bad}}
    @supports selector(ScrollBar) or selector(input) {Panel#target{--runtime-strict:bad}}
    @supports not selector(Panel:where(Label, NoSuchWidget)) {Panel#target{--runtime-negation:yes}}
    @supports (selector(Panel:has(> Label)) and selector(Label:nth-child(2n of Button, Label))) or selector(NoSuchWidget) {
      Panel#target{--runtime-nested:yes}
    }
    @supports selector(TextInput::placeholder) and selector(Strong) and selector(Label:lang(en, "fa")) {
      Panel#target{--runtime-rich:yes}
    }
    @supports selector(TextInput[required]) and selector(Label[name="Ladybyte" s]) and selector(Label:dir(rtl)) {
      Panel#target{--runtime-attribute:yes}
    }
    @supports selector(Panel/**/ > /**/Label) {Panel#target{--runtime-comment:yes}}
    @supports (--probe: selector([disabled])) {Panel#target{--runtime-literal:yes}}
    @supports unknown(selector(Panel)) {Panel#target{--runtime-unknown:bad}}
    @supports selector/**/(Panel) {Panel#target{--runtime-unknown:bad}}
    @supports selector (Panel) {Panel#target{--runtime-unknown:bad}}
    @supports selector(Unknown) {@layer high;}
    @layer low {Panel#target{--runtime-layer:low}}
    @layer high {Panel#target{--runtime-layer:high}}
    Panel#target {
      @supports selector(Label) {--runtime-child:yes;}
      @supports selector(Missing) {--runtime-child:bad;}
    }
  `;
  const runtimeScope=`
    @supports selector(Panel > Label) {
      :scope{padding:7px;& > Label{color:purple}}
    }
    @supports selector(Panel:is(Label, NoSuchWidget)) {
      :fullscreen{color:red}
      :scope{padding:99px;}
    }
    @supports not selector(Panel:is(Label, :bogus)) {Label{margin:6px;}}
  `;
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
      adapter.apply(0,"headBegin","",0);adapter.apply(0,"headStyle",${JSON.stringify(runtimeHead)},0);adapter.apply(0,"headCommit","",0);
      adapter.apply(2,"boundary","",1);adapter.apply(2,"scopeInline",${JSON.stringify(runtimeScope)},0);adapter.apply(2,"finishScope","",0);
      for(const name of ["base","body","negation","nested","rich","attribute","comment","literal","child"])
        expect(style.getPropertyValue("--runtime-"+name).trim()==="yes","runtime selector query failed: "+name);
      for(const name of ["strict","unknown"])
        expect(style.getPropertyValue("--runtime-"+name).trim()==="","false runtime selector query: "+name);
      expect(style.getPropertyValue("--runtime-layer").trim()==="high","false runtime feature established a layer");
      expect([...document.head.querySelectorAll("style")].some(s=>s.textContent.includes("selector([disabled])")),"runtime declaration value was rewritten");
      expect(getComputedStyle(scope).paddingTop==="7px","runtime scope selector condition");
      expect(getComputedStyle(inside).color==="rgb(128, 0, 128)","runtime scoped selection");
      expect(getComputedStyle(inside).marginTop==="6px","runtime scoped negated condition");
      expect(getComputedStyle(outside).color!=="rgb(128, 0, 128)","runtime scoped selector escaped");
      for(const invalid of ['@supports selector(Missing){@property --bad{syntax:"*";inherits:false;}}',
         '@supports selector(Missing){Label{background-image:url(missing.png)}}',
         '@supports selector(Missing){@import "bad.css";}',
         '@supports selector(Missing){Label{background:u/**/rl(x)}}',
         '@supports selector(Label){:fullscreen{color:red}}']){
        adapter.apply(2,"boundary","",1);adapter.apply(2,"scopeInline",invalid,0);
        let rejected=false;try{adapter.apply(2,"finishScope","",0)}catch(_){rejected=true;}
        expect(rejected,"runtime scope accepted unsafe or active unsupported selector: "+invalid);
      }
      document.getElementById("result").textContent="SELECTOR_SUPPORTS_PASSED";
    </script></body></html>`);
  const rendered=spawnSync(browser,["--headless=new","--disable-gpu",
    "--no-first-run","--disable-background-networking","--window-size=800,600",
    "--user-data-dir="+join(workspace,"profile"),"--dump-dom",pathToFileURL(page).href],
    {encoding:"utf8",timeout:30000,maxBuffer:2**20});
  assert.equal(rendered.status,0,rendered.stderr);
  assert.match(rendered.stdout,/<output id="result">SELECTOR_SUPPORTS_PASSED<\/output>/);
  console.log("Packaged and runtime selector conditions, strict false arms, imports and scoped styles passed in Chromium");
} finally {rmSync(workspace,{recursive:true,force:true});}
