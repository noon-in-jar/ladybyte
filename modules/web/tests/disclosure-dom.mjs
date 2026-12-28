// Exercise the real DOM adapter independently from the WASM compiler.
import {spawnSync} from "node:child_process";
import {mkdtempSync, readFileSync, writeFileSync, rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {pathToFileURL} from "node:url";
import assert from "node:assert/strict";

const browser = process.argv[2] || "chromium";
const workspace = mkdtempSync(join(tmpdir(), "ladybyte-disclosure-"));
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
  adapter.attach({_lb_event:(id,event,value)=>{
    events.push([id,event,value]);
    if(event===17) adapter.apply(101,"disclosureOpen","",Number(!root.querySelector("details").open));
  },_lb_flush:()=>{},_lb_viewport:()=>{}});
  make(101,73);make(102,74,101,0);adapter.apply(102,"text","Answer",0);
  make(103,8,101,1);
  adapter.apply(103,"textValue","Remember",0);
  const details=root.querySelector("details"),summary=details.querySelector("summary"),input=details.querySelector("input");
  adapter.apply(101,"boundary","",1);
  adapter.apply(101,"scopeInline","Details:open {padding:7px} Details:not(:open) {padding:3px} :scope:open > Summary {color:#123456}",0);
  adapter.apply(101,"finishScope","",0);
  expect(!details.open && !adapter.interactive(103),"body initially closed");
  expect(getComputedStyle(details).paddingLeft==="3px","closed selector");
  summary.click();
  expect(details.open && adapter.interactive(103) && events.length===1 && events[0][1]===17,"single user toggle");
  expect(getComputedStyle(details).paddingLeft==="7px" && getComputedStyle(summary).color==="rgb(18, 52, 86)","open selector and descendant");
  input.focus();
  adapter.apply(101,"disclosureOpen","",0);
  expect(!details.open && !adapter.interactive(103) && input.value==="Remember","silent collapse retains value");
  expect(document.activeElement===summary,"collapse restores summary focus");
  expect(getComputedStyle(details).paddingLeft==="3px","closed selector invalidation");
  adapter.apply(101,"disclosureOpen","",1);
  expect(details.open && events.length===1,"silent programmatic reopen");
  adapter.apply(103,"visible","",0);adapter.apply(101,"disclosureOpen","",0);adapter.apply(101,"disclosureOpen","",1);
  expect(input.hidden && !adapter.interactive(103),"authored hidden child stays hidden");
  document.getElementById("result").textContent="DISCLOSURE_DOM_PASSED";
</script></body></html>`;
  const path = join(workspace, "test.html");
  writeFileSync(path, html);
  const result = spawnSync(browser, ["--headless=new","--disable-gpu",
    "--no-first-run","--disable-background-networking","--user-data-dir="+join(workspace,"profile"),
    "--dump-dom",pathToFileURL(path).href], {encoding:"utf8",timeout:30000,maxBuffer:2**20});
  assert.equal(result.status, 0, result.stderr);
  assert.match(result.stdout, /<output id="result">DISCLOSURE_DOM_PASSED<\/output>/);
  console.log("Disclosure retained state, focus and one event passed");
} finally {
  rmSync(workspace,{recursive:true,force:true});
}
