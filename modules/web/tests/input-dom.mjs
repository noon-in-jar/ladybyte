// Exercise the real DOM adapter independently from the WASM compiler.
import {spawnSync} from "node:child_process";
import {mkdtempSync, readFileSync, writeFileSync, rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {pathToFileURL} from "node:url";
import assert from "node:assert/strict";

const browser = process.argv[2] || "chromium";
const workspace = mkdtempSync(join(tmpdir(), "ladybyte-input-"));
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
  const events=[];
  adapter.attach({_lb_event:(...args)=>events.push(args),_lb_flush:()=>{},_lb_viewport:()=>{}});
  make(101,8);
  const input=root.querySelector("input");
  for (const kind of ["search","email","url","tel","date","time","month","week","datetime-local"]) {
    adapter.apply(101,"inputKind",kind,0);
    expect(input.type===kind,"real HTML input: "+kind);
    adapter.apply(101,"password","",0);
    expect(input.type===kind,"password false does not remove kind");
    adapter.apply(101,"textValue","",0);
    adapter.apply(101,"selection","0",0);
    adapter.apply(101,"restoreTextValue","",0);
  }
  adapter.apply(101,"inputKind","date",0);
  adapter.apply(101,"textValue","2024-02-29",0);
  expect(adapter.textValue(101)==="2024-02-29","date value round trip");
  input.value="2025-03-04";
  input.dispatchEvent(new Event("input",{bubbles:true}));
  expect(events.at(-1)[1]===4,"typed input event");
  adapter.apply(101,"required","",1);
  expect(input.required,"native required property");
  make(102,61);
  make(103,62);
  const color=root.querySelector("input[type=color]"), date=root.querySelector('[data-lb="DatePicker"]');
  adapter.apply(102,"pickerValue","",0x0c2238ff);
  adapter.apply(103,"pickerValue","",20240229);
  expect(color.value==="#0c2238"&&date.value==="2024-02-29","typed picker values");
  color.value="#112233";
  color.dispatchEvent(new Event("change",{bubbles:true}));
  expect(JSON.stringify(events.at(-1))===JSON.stringify([102,13,0x112233ff]),"color picker payload");
  date.value="2025-05-03";
  date.dispatchEvent(new Event("change",{bubbles:true}));
  expect(JSON.stringify(events.at(-1))===JSON.stringify([103,12,20250503]),"date picker payload");
  adapter.apply(103,"enabled","",0);
  const count=events.length;
  date.dispatchEvent(new Event("change",{bubbles:true}));
  expect(events.length===count,"disabled picker is silent");
  document.getElementById("result").textContent="INPUT_DOM_PASSED";
</script></body></html>`;
  const path = join(workspace, "test.html");
  writeFileSync(path, html);
  const result = spawnSync(browser, ["--headless=new","--disable-gpu",
    "--no-first-run","--disable-background-networking","--user-data-dir="+join(workspace,"profile"),
    "--dump-dom",pathToFileURL(path).href], {encoding:"utf8",timeout:30000,maxBuffer:2**20});
  assert.equal(result.status, 0, result.stderr);
  assert.match(result.stdout, /<output id="result">INPUT_DOM_PASSED<\/output>/);
  console.log("Input kinds, native browser pickers, and typed event payloads passed");
} finally {
  rmSync(workspace,{recursive:true,force:true});
}
