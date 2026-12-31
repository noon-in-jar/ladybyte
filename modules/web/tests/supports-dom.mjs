// Exercise resource-free runtime feature queries through the real DOM adapter.
import {spawnSync} from "node:child_process";
import {mkdtempSync,mkdirSync,readFileSync,writeFileSync,rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {fileURLToPath,pathToFileURL} from "node:url";
import assert from "node:assert/strict";

const browser=process.argv[2]||"chromium";
const workspace=mkdtempSync(join(tmpdir(),"ladybyte-supports-dom-"));
try {
  const resources=join(workspace,"resources"),config=join(workspace,"resources.toml"),site=join(workspace,"site");
  mkdirSync(resources);writeFileSync(config,'[resources]\nroot="resources"\n[[package]]\nname="app"\n');
  writeFileSync(join(resources,"main.css"),"Label{color:black}");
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
      for(const value of ["auto","none","PRESERVE-PARENT-COLOR","inherit","INITIAL","unset","revert","revert-layer",
        "var(--mode)","var(--mode, none)","env(safe-area-inset-left, none)"])
        expect(CSS.supports("forced-color-adjust",value),"valid forced-color-adjust: "+value);
      for(const value of ["","bogus","auto none","inherit none","42","auto()",'"none"',"var()","env()"])
        expect(!CSS.supports("forced-color-adjust",value),"invalid forced-color-adjust: "+value);
      const root=document.querySelector("#app"),adapter=bridge(root,document.querySelector("#status"),${JSON.stringify(data)});
      adapter.apply(0,"start","",0);
      function node(id,type,name,parent){
        adapter.apply(id,"create","",type);adapter.apply(id,"id",name,0);adapter.apply(id,"place",String(parent),0);
        return document.getElementById(name);
      }
      const child=node(1,0,"head-child",0),scope=node(2,0,"scope-root",0),inside=node(3,2,"inside",2),outside=node(4,2,"outside",0);
      const headCss='Label{color:black}'+
        '@supports (ladybyte-unknown-feature:yes){@layer high;@property --head-feature{syntax:"<length>";inherits:false;initial-value:99px}}'+
        '@layer low{#head-child{color:red}} @layer high{#head-child{color:blue}}'+
        '@supports (forced-color-adjust:preserve-parent-color){@media (width >= 700px){@property --head-feature{syntax:"<length>";inherits:false;initial-value:28px}}'+
        '@media (width < 700px){@property --head-feature{syntax:"<length>";inherits:false;initial-value:14px}}}'+
        '#head-child{width:var(--head-feature,5px);height:30px}'+
        '@supports (forced-color-adjust:bogus){#head-child{width:999px}}';
      adapter.apply(0,"headBegin","",0);adapter.apply(0,"headStyle",headCss,0);adapter.apply(0,"headCommit","",0);
      const scopedCss='@supports (ladybyte-unknown-feature:yes){:scope{padding:99px;Label{color:green}}}'+
        '@SUPPORTS (forced-color-adjust:auto){@media (width >= 700px){:scope{padding:9px;& > Label{color:red}}}'+
        '@media (width < 700px){:scope{padding:3px;& > Label{color:blue}}}}';
      adapter.apply(2,"boundary","",1);adapter.apply(2,"scopeInline",scopedCss,0);adapter.apply(2,"finishScope","",0);
      const wide=innerWidth>=700;
      expect(getComputedStyle(child).width===(wide?"28px":"14px"),"runtime feature registration");
      expect(getComputedStyle(child).color==="rgb(0, 0, 255)","false feature established a layer");
      expect(getComputedStyle(scope).paddingTop===(wide?"9px":"3px"),"scoped feature root");
      expect(getComputedStyle(inside).color===(wide?"rgb(255, 0, 0)":"rgb(0, 0, 255)"),"scoped feature nested selector");
      expect(getComputedStyle(outside).color==="rgb(0, 0, 0)","scoped feature leaked outside boundary");
      for(const unsafe of ['@supports (ladybyte-unknown-feature:yes){@import "bad.css";}',
        '@supports (background-image:url(missing.png)){Label{color:red}}',
        '@supports (ladybyte-unknown-feature:yes){Label{background:u/**/rl(x)}}',
        '@supports-x (color:red){Label{color:red}}']){
        adapter.apply(0,"headBegin","",0);adapter.apply(0,"headStyle",unsafe,0);
        let rejected=false;try{adapter.apply(0,"headCommit","",0)}catch(_){rejected=true}
        expect(rejected,"unsafe runtime feature accepted: "+unsafe);
        expect(getComputedStyle(child).width===(wide?"28px":"14px"),"invalid Head erased active feature registration");
      }
      for(const invalid of ['@supports (ladybyte-unknown-feature:yes){@property --x{syntax:"*";inherits:false}}',
        '@supports (ladybyte-unknown-feature:yes){@layer a{Label{color:red}}}']){
        adapter.apply(2,"boundary","",1);adapter.apply(2,"scopeInline",invalid,0);
        let rejected=false;try{adapter.apply(2,"finishScope","",0)}catch(_){rejected=true}
        expect(rejected,"scoped feature registered a document-global definition");
      }
      document.getElementById("result").textContent="SUPPORTS_DOM_PASSED";
    </script></body></html>`);
  for(const size of ["800,600","600,800"]){
    const rendered=spawnSync(browser,["--headless=new","--disable-gpu",
      "--no-first-run","--disable-background-networking","--window-size="+size,
      "--user-data-dir="+join(workspace,"profile"),"--dump-dom",pathToFileURL(page).href],
      {encoding:"utf8",timeout:30000,maxBuffer:2**20});
    assert.equal(rendered.status,0,rendered.stderr);
    assert.match(rendered.stdout,/<output id="result">SUPPORTS_DOM_PASSED<\/output>/);
  }
  console.log("Runtime declaration feature queries passed in Chromium portrait and landscape");
} finally {rmSync(workspace,{recursive:true,force:true});}
