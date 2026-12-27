// Exercise the real DOM adapter independently from the WASM compiler.
import {spawnSync} from "node:child_process";
import {mkdtempSync, readFileSync, writeFileSync, rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {pathToFileURL} from "node:url";
import assert from "node:assert/strict";

const browser = process.argv[2] || "chromium";
const workspace = mkdtempSync(join(tmpdir(), "ladybyte-semantic-"));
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
  const adapter = bridge(root, document.getElementById("status"), {global:[],css:{"app://direction.css":"#text-row{direction:rtl}"},scoped:{}});
  const tags = ["div","span","address","article","aside","footer","header","hgroup","main","nav","section","search","figure","figcaption"];
  function make(id, kind, parent=0, index=0) {
    adapter.apply(id,"create","",kind);
    adapter.apply(id,"place",String(parent),index);
  }
  for (let i=0;i<tags.length;i++) {
    make(i+1,17+i,0,i);
    expect(root.children[i].localName===tags[i], tags[i]);
  }
  const main = root.querySelector("main");
  expect(main.getBoundingClientRect().height===0, "host sizing leaked to semantic main");
  const span = root.querySelector("[data-lb=Span]");
  expect(getComputedStyle(span).display==="inline-flex", "inline container");
  make(20,3,9,0);
  adapter.apply(20,"text","Go",0);
  const button = main.firstElementChild;
  adapter.apply(9,"text","Heading",0);
  expect(main.firstElementChild===button && main.firstChild.data==="Heading", "lost child");
  adapter.apply(9,"text","",0);
  expect(main.firstElementChild===button, "cleared child");
  adapter.apply(20,"place","2",0);
  expect(span.firstElementChild===button, "replaced child during move");
  adapter.apply(20,"remove","",0);
  for (let i=1;i<=tags.length;i++) adapter.apply(i,"remove","",0);
  expect(root.children.length===0 && document.documentElement.matches(":root"), "root ownership");
  make(31,0); adapter.apply(31,"orientation","",0);
  make(32,3,31,0); make(33,3,31,1); make(34,3,31,2);
  const row = root.firstElementChild;
  const [one,two,three] = row.children;
  one.textContent="1"; two.textContent="2"; three.textContent="3";
  const x = el => el.getBoundingClientRect().x;
  expect(x(one)<x(two) && x(two)<x(three),"LTR order");
  one.focus();
  adapter.apply(0,"direction","rtl",0);
  expect(document.documentElement.dir==="rtl" && x(one)>x(two) && x(two)>x(three),"RTL order");
  expect(row.firstElementChild===one && document.activeElement===one,"RTL changed identity/focus");
  adapter.apply(31,"direction","ltr",0);
  expect(x(one)<x(two),"subtree override");
  adapter.apply(31,"css","direction: rtl",0);
  adapter.apply(31,"orientation","",0);
  expect(x(one)>x(two),"author CSS overrides dir");
  adapter.apply(31,"css","",0);
  adapter.apply(31,"orientation","",0);
  adapter.apply(31,"direction","",0);
  const directionSheet=document.createElement("style");
  directionSheet.textContent=":root{direction:ltr}";
  document.head.append(directionSheet);
  expect(x(one)<x(two),"document root CSS overrides default direction");
  directionSheet.remove();
  expect(x(one)>x(two),"inherited direction restored");
  adapter.apply(0,"direction","ltr",0);
  expect(x(one)<x(two),"live LTR switch");
  make(40,0,0,1); adapter.apply(40,"id","text-row",0);
  make(41,2,40,0); make(42,8,40,1); make(43,9,40,2);
  const group=root.lastElementChild;
  const [label,input,area]=group.children;
  adapter.apply(41,"css","display:block;width:200px",0);
  adapter.apply(41,"text","English\\nשלום\\nالعربية",0);
  const paragraphX = offset => {
    const range=document.createRange();
    range.setStart(label.firstChild,offset); range.setEnd(label.firstChild,offset+1);
    return range.getBoundingClientRect().x-label.getBoundingClientRect().x;
  };
  expect(paragraphX(0)<5 && paragraphX(8)>100 && paragraphX(13)>100,"independent paragraph alignment");
  adapter.apply(0,"direction","rtl",0);
  expect(paragraphX(0)<5 && paragraphX(8)>100,"locale must not force text");
  adapter.apply(42,"textValue","English",0);
  input.focus(); input.setSelectionRange(2,4);
  expect(getComputedStyle(input).direction==="ltr","Latin input in RTL locale");
  input.value="שלום"; input.setSelectionRange(1,2);
  input.dispatchEvent(new Event("input"));
  expect(getComputedStyle(input).direction==="rtl" && input.selectionStart===1 && input.selectionEnd===2,"auto input direction preserves selection");
  adapter.apply(42,"textValue","123",0);
  expect(getComputedStyle(input).direction==="rtl","neutral text inherits layout");
  adapter.apply(43,"textValue","English\\nالعربية",0);
  expect(getComputedStyle(area).unicodeBidi==="plaintext","textarea per-paragraph bidi");
  adapter.apply(40,"direction","ltr",0);
  expect(paragraphX(8)<100 && getComputedStyle(area).unicodeBidi==="isolate","explicit subtree direction");
  adapter.apply(40,"direction","",0);
  expect(paragraphX(8)>100,"clearing explicit direction restores auto");
  adapter.apply(41,"css","display:block;width:200px;direction:ltr",0);
  expect(paragraphX(8)<100,"inline CSS direction override");
  adapter.apply(41,"css","display:block;width:200px",0);
  adapter.apply(0,"global","app://direction.css",0);
  expect(paragraphX(0)>100 && getComputedStyle(area).unicodeBidi==="isolate","author sheet direction inherited");
  adapter.apply(31,"css","padding:1px 2px 3px 4px;padding-inline:8px 9px;padding-left:12px;direction:rtl;inline-size:60px;min-inline-size:80px;border-inline-start:2px solid red",0);
  let logical=getComputedStyle(row);
  expect(logical.paddingLeft==="12px" && logical.paddingRight==="8px" && logical.borderRightWidth==="2px","logical mapping and cascade");
  adapter.apply(31,"css","padding:1px 2px 3px 4px;--edge:11px;padding-inline-start:var(--edge);direction:ltr",0);
  logical=getComputedStyle(row);
  expect(logical.paddingLeft==="11px" && logical.paddingRight==="2px","logical variable mapping");
  adapter.apply(0,"reset","",0);
  expect(!document.documentElement.hasAttribute("dir"),"reset leaked direction");
  document.getElementById("result").textContent="SEMANTIC_DOM_PASSED";
</script></body></html>`;
  const path = join(workspace, "test.html");
  writeFileSync(path, html);
  const result = spawnSync(browser, ["--headless=new","--disable-gpu",
    "--no-first-run","--disable-background-networking","--user-data-dir="+join(workspace,"profile"),
    "--dump-dom",pathToFileURL(path).href], {encoding:"utf8",timeout:30000,maxBuffer:2**20});
  assert.equal(result.status, 0, result.stderr);
  assert.match(result.stdout, /<output id="result">SEMANTIC_DOM_PASSED<\/output>/);
  console.log("Semantic elements, host root, DOM retention and direction passed");
} finally {
  rmSync(workspace,{recursive:true,force:true});
}
