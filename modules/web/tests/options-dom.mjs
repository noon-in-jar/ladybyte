// Exercise the real DOM adapter independently from the WASM compiler.
import {spawnSync} from "node:child_process";
import {mkdtempSync, readFileSync, writeFileSync, rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {pathToFileURL} from "node:url";
import assert from "node:assert/strict";

const browser = process.argv[2] || "chromium";
const workspace = mkdtempSync(join(tmpdir(), "ladybyte-options-"));
try {
  const script = readFileSync(new URL("../dom.js", import.meta.url), "utf8")
    .replace(/window\.ladybyte = mountLadybyte\([^\n]*\);/, "");
  const host = readFileSync(new URL("../index.html", import.meta.url), "utf8");
  const styles = host.match(/<style>[\s\S]*?<\/style>/)[0];
  const html = `<!doctype html><html>${styles}<body>
<div id="app"></div><p id="status"></p><output id="result">FAILED</output>
<script>${script}</script>
<script>
  const expect = (ok, message) => {if (!ok) throw Error(message)};
  const root = document.getElementById("app");
  const adapter = bridge(root, document.getElementById("status"), {global:[],
    css:{"app://styles/theme.css":"main {color:blue}","app://direction.css":"#text-row{direction:rtl}"}, scoped:{},
    images:{"app://icon.png":"assets/icon.png"}});
  function make(id,kind,parent=0,index=0) {
    adapter.apply(id,"create","",kind);
    adapter.apply(id,"place",String(parent),index);
  }
  make(101,14);
  adapter.apply(101,"optionsBegin","",0);
  adapter.apply(101,"option","German",0);
  adapter.apply(101,"optionValue","de",0);
  adapter.apply(101,"optionsGroup","Unavailable",1);
  adapter.apply(101,"option","French",0);
  adapter.apply(101,"optionValue","fr",0);
  adapter.apply(101,"optionsGroupEnd","",0);
  adapter.apply(101,"optionsGroup","Available",0);
  adapter.apply(101,"option","日本語",0);
  adapter.apply(101,"optionValue","ja",0);
  adapter.apply(101,"option","Blocked",1);
  adapter.apply(101,"optionsGroupEnd","",0);
  adapter.apply(101,"optionsCommit","",2);
  const select=root.querySelector("select");
  expect(select.children[1].tagName==="OPTGROUP" && select.children[1].disabled,"actual disabled group");
  expect(select.options.length===4 && select.selectedIndex===2 && select.value==="ja","flattened selection value");
  expect(select.options[3].disabled && select.options[1].parentElement.disabled,"disabled option and group");
  adapter.apply(101,"selectedIndex","",-1);
  expect(select.selectedIndex===-1,"clear select");
  make(102,8,0,1);
  make(103,8,0,2);
  for(const id of [102,103]){
    adapter.apply(id,"suggestionsBegin","",0);
    adapter.apply(id,"suggestion","Berlin",0);
    adapter.apply(id,"suggestionLabel","Capital",0);
    adapter.apply(id,"suggestion","Unavailable",1);
    adapter.apply(id,"suggestionLabel","Disabled",0);
    adapter.apply(id,"suggestionsCommit","",2);
  }
  const [first,second]=root.querySelectorAll("input");
  expect(first.list.tagName==="DATALIST" && first.list!==second.list,"actual unique datalist");
  expect(first.list.options[0].value==="Berlin" && first.list.options[0].label==="Capital","suggestion label and value");
  expect(first.list.options[1].disabled,"disabled suggestion");
  const oldList=first.list;
  adapter.apply(102,"password","",1);
  expect(!first.hasAttribute("list"),"secure field has no suggestions");
  adapter.apply(102,"password","",0);
  expect(first.list===oldList,"restore suggestions");
  const events=[];
  adapter.attach({_lb_event:(...args)=>events.push(args),_lb_flush:()=>{},_lb_viewport:()=>{}});
  first.focus();
  first.value="Free input allowed";
  first.dispatchEvent(new Event("input",{bubbles:true}));
  expect(first.value==="Free input allowed" && JSON.stringify(events).includes("[102,4,0]"),"nonrestricting suggestions");
  adapter.apply(102,"suggestionsBegin","",0);
  adapter.apply(102,"suggestionsCommit","",0);
  expect(!first.list && !oldList.isConnected,"cleared suggestions removed");
  const secondList=second.list;
  adapter.apply(103,"remove","",0);
  expect(!secondList.isConnected,"unmounted datalist removed");
  document.getElementById("result").textContent="OPTIONS_DOM_PASSED";
</script></body></html>`;
  const path = join(workspace, "test.html");
  writeFileSync(path, html);
  const result = spawnSync(browser, ["--headless=new","--disable-gpu",
    "--no-first-run","--disable-background-networking","--user-data-dir="+join(workspace,"profile"),
    "--dump-dom",pathToFileURL(path).href], {encoding:"utf8",timeout:30000,maxBuffer:2**20});
  assert.equal(result.status, 0, result.stderr);
  assert.match(result.stdout, /<output id="result">OPTIONS_DOM_PASSED<\/output>/);
  console.log("Structured options and datalist DOM projection passed");
} finally {
  rmSync(workspace,{recursive:true,force:true});
}
