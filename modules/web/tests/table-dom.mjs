// Exercise the real DOM adapter independently from the WASM compiler.
import {spawnSync} from "node:child_process";
import {mkdtempSync, readFileSync, writeFileSync, rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {pathToFileURL} from "node:url";
import assert from "node:assert/strict";

const browser = process.argv[2] || "chromium";
const workspace = mkdtempSync(join(tmpdir(), "ladybyte-tables-"));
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
  make(101,63); // table
  make(102,64,101,0); adapter.apply(102,"text","Vocabulary",0);
  make(103,65,101,1);
  make(104,66,103,0); adapter.apply(104,"columnSpan","",3);
  make(105,67,101,2); make(106,70,105,0);
  make(107,71,106,0); adapter.apply(107,"columnSpan","",2);
  adapter.apply(107,"headerScope","colgroup",0); adapter.apply(107,"text","Word",0);
  make(108,71,106,1); adapter.apply(108,"headerScope","col",0);
  make(109,68,101,3); make(110,70,109,0);
  make(111,72,110,0); adapter.apply(111,"text","Alpha",0);
  make(112,72,110,1); adapter.apply(112,"text","Beta",0);
  make(113,72,110,2); make(114,8,113,0);
  make(115,69,101,4); make(116,70,115,0);
  make(117,72,116,0); adapter.apply(117,"columnSpan","",3);
  const t=root.querySelector("table");
  const head=t.tHead.rows[0], row=t.tBodies[0].rows[0];
  expect(t.caption.textContent==="Vocabulary" && t.tFoot.rows.length===1,"real HTML table structure");
  expect(t.querySelector("col").span===3 && head.cells[0].colSpan===2 && head.cells[0].scope==="colgroup","column metadata");
  adapter.apply(103,"columnSpan","",2);
  expect(!t.querySelector("colgroup").hasAttribute("span"),"explicit col children override group span");
  adapter.apply(104,"remove","",0);
  expect(t.querySelector("colgroup").span===2,"empty colgroup retains its explicit span");
  make(104,66,103,0); adapter.apply(104,"columnSpan","",3);
  expect(!t.querySelector("colgroup").hasAttribute("span"),"reattached columns clear group span");
  expect(getComputedStyle(t).display==="table" && getComputedStyle(row).display==="table-row","table layout not flex");
  const x = e=>e.getBoundingClientRect().x;
  const w = e=>e.getBoundingClientRect().width;
  expect(Math.abs(w(head.cells[0])-w(row.cells[0])-w(row.cells[1]))<2,"aligned spanning tracks");
  expect(Math.abs(x(head.cells[1])-x(row.cells[2]))<2,"aligned last track");
  adapter.apply(101,"css","direction:rtl",0);
  expect(x(row.cells[0])>x(row.cells[2]),"RTL logical order");
  make(118,70,109,1); make(119,72,118,0);
  const input=row.querySelector("input");
  input.focus(); adapter.apply(110,"place","109",1);
  expect(t.tBodies[0].rows[1]===row && document.activeElement===input,"keyed move retains focused editor");
  let rejected=false;try { make(120,72,109,0); } catch { rejected=true; }
  expect(rejected && t.tBodies[0].rows.length===2,"invalid child rejected");
  rejected=false;try { adapter.apply(111,"columnSpan","",0); } catch { rejected=true; }
  expect(rejected && row.cells[0].colSpan===1,"invalid span rejected");
  document.getElementById("result").textContent="TABLE_DOM_PASSED";
</script></body></html>`;
  const path = join(workspace, "test.html");
  writeFileSync(path, html);
  const result = spawnSync(browser, ["--headless=new","--disable-gpu",
    "--no-first-run","--disable-background-networking","--user-data-dir="+join(workspace,"profile"),
    "--dump-dom",pathToFileURL(path).href], {encoding:"utf8",timeout:30000,maxBuffer:2**20});
  assert.equal(result.status, 0, result.stderr);
  assert.match(result.stdout, /<output id="result">TABLE_DOM_PASSED<\/output>/);
  console.log("Semantic tables, colspan, RTL and retained focus passed");
} finally {
  rmSync(workspace,{recursive:true,force:true});
}
