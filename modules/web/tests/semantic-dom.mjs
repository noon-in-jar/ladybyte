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
  // Raw CSS attaches to the nearest retained boundary, including the root.
  make(70,0); make(71,3,70); make(72,0,70,1);
  make(73,3,72); make(74,3,0,1);
  const panel = root.firstElementChild, scopedButton = panel.firstElementChild;
  const innerButton = panel.children[1].firstElementChild, peer = root.children[1];
  adapter.apply(70,"classes","player",0);
  adapter.apply(70,"boundary","",1);
  adapter.apply(70,"scopeInline","/* plain CSS */ .player { padding: 16px; } Button { border-radius: 8px; }",0);
  adapter.apply(70,"finishScope","",0);
  adapter.apply(72,"boundary","",1);
  adapter.apply(72,"scopeInline","Button { border-radius: 3px; }",0);
  adapter.apply(72,"finishScope","",0);
  expect(getComputedStyle(panel).paddingLeft==="16px", "scope root");
  expect(getComputedStyle(scopedButton).borderRadius==="8px", "scope descendant");
  expect(getComputedStyle(innerButton).borderRadius==="3px", "nearest boundary");
  expect(getComputedStyle(peer).borderRadius!=="8px", "scope sibling leak");
  adapter.apply(70,"boundary","",0);
  expect(getComputedStyle(scopedButton).borderRadius!=="8px", "scope removal");
  expect(panel.firstElementChild===scopedButton, "scope update retained identity");
  for (const id of [71,73,72,70,74]) adapter.apply(id,"remove","",0);
  // Explicit Window projects onto the one existing document root.
  const realHtml = document.documentElement, realBody = document.body;
  realHtml.lang = "en";
  realBody.className = "prior";
  const hostStatus = document.getElementById("status");
  make(42,31); make(43,32,42);
  adapter.apply(42,"classes","window-test",0);
  adapter.apply(43,"classes","body-test",0);
  const blocks = ["h1","h2","h3","h4","h5","h6","p","pre","blockquote","br","hr"];
  for (let i=0;i<blocks.length;i++) {
    make(44+i,33+i,43,i);
    adapter.apply(44+i,"text","Text",0);
    expect(root.children[i].localName===blocks[i], "real "+blocks[i]);
  }
  expect(document.documentElement===realHtml && realHtml.matches(":root.window-test[data-lb=Window]"), "existing document root");
  expect(document.body===realBody && realBody.matches(".body-test[data-lb=Body]"), "existing document body");
  expect(realHtml.lang==="en" && hostStatus.isConnected, "host state preserved");
  expect(root.children[0].textContent==="Text" && root.children[9].textContent==="", "text and void elements");
  adapter.apply(44,"text","New",0);
  expect(root.children[0].textContent==="New", "heading updates");
  // Imperative replacement creates the new root before destroying old one.
  make(60,0,0,0);
  for (let i=0;i<blocks.length;i++) adapter.apply(44+i,"remove","",0);
  adapter.apply(43,"remove","",0); adapter.apply(42,"remove","",0);
  expect(root.children.length===1 && root.firstElementChild.dataset.lb==="Panel", "ordinary root retained");
  expect(realHtml.lang==="en" && !realHtml.hasAttribute("data-lb") && !realHtml.className, "root restored");
  expect(realBody.className==="prior" && hostStatus.isConnected, "body restored");
  adapter.apply(60,"remove","",0);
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
