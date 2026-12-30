// Run the packaged CSS through the actual DOM adapter and Chromium CSSOM.
import {spawnSync} from "node:child_process";
import {mkdtempSync, mkdirSync, readFileSync, writeFileSync, rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {fileURLToPath,pathToFileURL} from "node:url";
import assert from "node:assert/strict";

const browser=process.argv[2]||"chromium";
const workspace=mkdtempSync(join(tmpdir(),"ladybyte-registered-css-"));
try {
  const resources=join(workspace,"resources");
  const config=join(workspace,"resources.toml");
  const site=join(workspace,"site");
  mkdirSync(resources);
  writeFileSync(config,'[resources]\nroot="resources"\n[[package]]\nname="app"\n');
  writeFileSync(join(resources,"main.css"),`
    @property --size {syntax:"<length>";inherits:true;initial-value:8px}
    @property --ink {syntax:"<color>";inherits:false;initial-value:#116655}
    @property --mix {syntax:"<color>";inherits:true;initial-value:blue}
    @property --time {syntax:"<time>";inherits:true;initial-value:1s}
    @property --dots {syntax:"<resolution>";inherits:true;initial-value:1dppx}
    @property --measure {syntax:"<length>";inherits:false;initial-value:3px}
    @layer low, high;
    @layer low {#cycle {--measure:2px}}
    @layer high {#cycle {--measure:var(--missing,revert-layer)}}
    Panel#parent {font-size:20px;--size:1em;--ink:red;
      --mix:color-mix(in srgb,currentColor,blue);--time:calc(1s + 250ms);--dots:calc(1dppx + 48dpi)}
    Label#child {font-size:16px;padding:var(--size);color:var(--ink);border:1px solid var(--mix)}
    Panel#parent::before {content:"value";color:var(--ink);padding:var(--size)}
    Label#invalid {--size:red; padding:var(--size,31px);color:var(--ink)}
    #cycle {font-size:var(--measure)}
  `);
  const packed=spawnSync("python3",["-c",
    "import sys;sys.path.insert(0,sys.argv[1]);import bundle;from pathlib import Path;bundle.package(Path(sys.argv[2]),Path(sys.argv[3]),Path(sys.argv[4]),'app://main.css')",
    fileURLToPath(new URL("../",import.meta.url)),config,resources,site],{encoding:"utf8"});
  assert.equal(packed.status,0,packed.stderr);
  const data=JSON.parse(readFileSync(join(site,"resources.json"),"utf8"));
  assert.ok(!Object.hasOwn(data.scoped,"app://main.css"));
  const script=readFileSync(join(site,"dom.js"),"utf8")
    .replace(/window\.ladybyte = mountLadybyte\([^\n]*\);/,"");
  const html=`<!doctype html><meta charset=utf-8><body>
  <div id="app"></div><p id="status"></p><output id="result">FAILED</output>
  <script>${script}</script>
  <script>
  const expect=(ok,message)=>{if(!ok){document.getElementById("result").textContent=message;throw Error(message)}};
  const root=document.querySelector("#app");
  const adapter=bridge(root,document.querySelector("#status"),${JSON.stringify(data)});
  adapter.apply(0,"start","",0);
  function node(id,type,name,parent){
    adapter.apply(id,"create","",type);adapter.apply(id,"id",name,0);adapter.apply(id,"place",String(parent),0);
    return document.getElementById(name);
  }
  const parent=node(1,0,"parent",0);
  const child=node(2,2,"child",1);
  const invalid=node(3,2,"invalid",1);
  const cycle=node(4,2,"cycle",0);
  const style=getComputedStyle(child);
  expect(style.paddingTop==="20px","computed inherited unit: "+style.paddingTop);
  expect(style.color==="rgb(17, 102, 85)","non-inheriting default: "+style.color);
  expect(style.getPropertyValue("--time").trim()==="1.25s","time math");
  expect(style.getPropertyValue("--dots").trim()==="1.5dppx","resolution math");
  expect(getComputedStyle(invalid).paddingTop==="20px","invalid inherits computed parent");
  expect(getComputedStyle(parent,"::before").color==="rgb(17, 102, 85)","generated registered default");
  expect(getComputedStyle(parent,"::before").paddingTop==="20px","generated computed length");
  expect(style.borderTopColor==="color(srgb 0.0333333 0.2 0.666667)","symbolic currentColor: "+style.borderTopColor);
  expect(getComputedStyle(cycle).fontSize==="2px","computed registered layer rollback");
  adapter.apply(1,"css","font-size:30px",0);
  expect(getComputedStyle(child).paddingTop==="30px","live originating font change");
  const headParent=node(5,0,"head-parent",0), headChild=node(6,2,"head-child",5);
  const headCss='@layer head-low,head-high;'+
    '@layer head-high {@property --head-ink {syntax:"<color>";inherits:false;initial-value:green}'+
    'Panel#head-parent {font-size:20px;--head-padding:1em; & > Label#head-child {color:var(--head-ink);padding:var(--head-padding)}}}'+
    '@layer head-low {@property --head-ink {syntax:"<color>";inherits:false;initial-value:red} #head-child {color:blue;padding:1px}}'+
    '@layer outer{@layer inner{#head-child{margin-left:7px}}}@layer{#head-child{margin-top:5px}}'+
    '@property --head-padding {syntax:"<length>";inherits:true;initial-value:3px}';
  adapter.apply(0,"headBegin","",0);
  adapter.apply(0,"headStyle",headCss,0);
  adapter.apply(0,"headCommit","",0);
  expect(getComputedStyle(headChild).color==="rgb(0, 128, 0)","runtime layer registration priority");
  expect(getComputedStyle(headChild).paddingTop==="20px","runtime nested typed length");
  expect(getComputedStyle(headChild).marginLeft==="7px"&&getComputedStyle(headChild).marginTop==="5px","nested and anonymous layers");
  for(const unsafe of ['@layer a{@import "remote.css";}',
    '@property --x{syntax:"*";inherits:false;initial-value:u/**/rl(x)}',
    '@layerx a{Label{color:red}}','@property-x --x{syntax:"*";inherits:false;}']) {
    adapter.apply(0,"headBegin","",0);adapter.apply(0,"headStyle",unsafe,0);
    let rejected=false;try{adapter.apply(0,"headCommit","",0)}catch(_){rejected=true}
    expect(rejected,"unsafe runtime group accepted");
    expect(getComputedStyle(headChild).color==="rgb(0, 128, 0)","failed Head replaced current styles");
  }
  adapter.apply(5,"boundary","",1);adapter.apply(5,"scopeInline",headCss,0);
  let scopedRejected=false;try{adapter.apply(5,"finishScope","",0)}catch(_){scopedRejected=true}
  expect(scopedRejected,"document groups leaked into component scope");
  adapter.apply(0,"headBegin","",0);adapter.apply(0,"headCommit","",0);
  expect(getComputedStyle(headChild).paddingTop!=="20px","removed Head left registered CSS active");
  document.getElementById("result").textContent="REGISTERED_PROPERTIES_PASSED";
  </script></body></html>`;
  const path=join(workspace,"test.html");writeFileSync(path,html);
  const result=spawnSync(browser,["--headless=new","--disable-gpu","--no-first-run",
    "--disable-background-networking","--user-data-dir="+join(workspace,"profile"),
    "--dump-dom",pathToFileURL(path).href],{encoding:"utf8",timeout:30000,maxBuffer:2**20});
  assert.equal(result.status,0,result.stderr);
  assert.match(result.stdout,/<output id="result">REGISTERED_PROPERTIES_PASSED<\/output>/);
  console.log("Packaged and Head registered properties, layers and retained DOM updates passed");
} finally {rmSync(workspace,{recursive:true,force:true});}
