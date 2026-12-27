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
  const adapter = bridge(root, document.getElementById("status"), {global:[],
    css:{"app://styles/theme.css":"main {color:blue}"}, scoped:{},
    images:{"app://icon.png":"assets/icon.png"}});
  const title = document.title;
  adapter.apply(0,"headBegin","",0);
  adapter.apply(0,"headTitle","Metadata test",0);
  adapter.apply(0,"headMeta","description\\nNative and Web",0);
  adapter.apply(0,"headLink","app://styles/theme.css",0);
  adapter.apply(0,"headStyle","main {color:red}",0);
  adapter.apply(0,"headIcon","app://icon.png",0);
  adapter.apply(0,"headCommit","",0);
  expect(document.title==="Metadata test" && document.head.querySelector('meta[name=description]').content==="Native and Web", "document metadata");
  expect(document.head.querySelector('link[rel=icon]').getAttribute("href")==="assets/icon.png", "icon metadata");
  adapter.apply(0,"headBegin","",0);
  adapter.apply(0,"headTitle","Broken",0);
  adapter.apply(0,"headLink","app://missing.css",0);
  let rejected=false;
  try { adapter.apply(0,"headCommit","",0); } catch (_) { rejected=true; }
  expect(rejected && document.title==="Metadata test", "failed head must preserve previous metadata");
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
  expect(getComputedStyle(main).color==="rgb(255, 0, 0)", "document style order");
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
  adapter.apply(0,"reset","",0);
  expect(document.title===title && !document.head.querySelector("meta[name=description]")
    && !document.head.querySelector("link[rel=icon]"), "metadata restoration");
  document.getElementById("result").textContent="SEMANTIC_DOM_PASSED";
</script></body></html>`;
  const path = join(workspace, "test.html");
  writeFileSync(path, html);
  const result = spawnSync(browser, ["--headless=new","--disable-gpu",
    "--no-first-run","--disable-background-networking","--user-data-dir="+join(workspace,"profile"),
    "--dump-dom",pathToFileURL(path).href], {encoding:"utf8",timeout:30000,maxBuffer:2**20});
  assert.equal(result.status, 0, result.stderr);
  assert.match(result.stdout, /<output id="result">SEMANTIC_DOM_PASSED<\/output>/);
  console.log("Semantic elements, host root and DOM retention passed");
} finally {
  rmSync(workspace,{recursive:true,force:true});
}
