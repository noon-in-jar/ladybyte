// Exercise the real DOM adapter independently from the WASM compiler.
import {spawnSync} from "node:child_process";
import {mkdtempSync, readFileSync, writeFileSync, rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {pathToFileURL} from "node:url";
import assert from "node:assert/strict";

const browser = process.argv[2] || "chromium";
const workspace = mkdtempSync(join(tmpdir(), "ladybyte-forms-"));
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
  const activations = [];
  adapter.attach({_lb_event:(...args)=> {
    activations.push(args);
    if (args[1]===14) adapter.apply(104,"formFocus","",0);
  },_lb_flush:()=>{},_lb_viewport:()=>{}});
  make(101,51); // form
  make(102,52,101,0); // fieldset
  make(103,53,102,0); adapter.apply(103,"text","Account",0);
  make(104,8,102,1); adapter.apply(104,"id","username",0); adapter.apply(104,"formName","username",0);
  make(105,2,102,2); adapter.apply(105,"labelFor","username",0);
  make(106,54,102,3); adapter.apply(106,"text","Output",0);
  make(107,55,101,1); adapter.apply(107,"min","",2); adapter.apply(107,"max","",10); adapter.apply(107,"value","",4);
  make(108,3,101,2); adapter.apply(108,"buttonRole","",1);
  make(109,3,101,3); adapter.apply(109,"buttonRole","",2);
  const form = root.querySelector("form"), label = form.querySelector("label");
  const input = form.querySelector("input"), fieldset = form.querySelector("fieldset");
  expect(fieldset.firstElementChild.localName==="legend", "fieldset legend");
  expect(form.querySelector("output").value==="Output", "output DOM value");
  expect(label.control===input && input.name==="username", "HTML association and name");
  label.click();
  expect(document.activeElement===input && JSON.stringify(activations)==="[[105,14,0]]", "label focus exactly once");
  form.querySelector("button[type=submit]").click();
  form.querySelector("button[type=reset]").click();
  form.requestSubmit(); form.reset();
  expect(JSON.stringify(activations)==="[[105,14,0],[108,0,0],[109,0,0],[101,15,0],[101,16,0]]","prevent native submit/reset and single dispatch");
  const meter = form.querySelector("meter");
  expect(meter.min===2 && meter.max===10 && meter.value===4, "bounded scalar DOM meter");
  adapter.apply(102,"enabled","",0); label.click();
  expect(activations.length===5 && input.matches(":disabled"), "disabled fieldset");
  let rejected=false;
  try { make(110,51,102,4); } catch { rejected=true; }
  expect(rejected && !fieldset.querySelector("form"),"nested form");
  rejected=false;
  try { make(111,53,102,4); } catch { rejected=true; }
  expect(rejected,"late legend");
  document.getElementById("result").textContent="FORM_DOM_PASSED";
</script></body></html>`;
  const path = join(workspace, "test.html");
  writeFileSync(path, html);
  const result = spawnSync(browser, ["--headless=new","--disable-gpu",
    "--no-first-run","--disable-background-networking","--user-data-dir="+join(workspace,"profile"),
    "--dump-dom",pathToFileURL(path).href], {encoding:"utf8",timeout:30000,maxBuffer:2**20});
  assert.equal(result.status, 0, result.stderr);
  assert.match(result.stdout, /<output id="result">FORM_DOM_PASSED<\/output>/);
  console.log("Form tags, associated labels, disabled groups and submission routing passed");
} finally {
  rmSync(workspace,{recursive:true,force:true});
}
