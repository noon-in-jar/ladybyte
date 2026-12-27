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
  const adapter = bridge(root, document.getElementById("status"), {global:[],css:{},scoped:{}});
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
  // Material foundation is opt-in and root scoped. Applying and clearing a
  // theme keeps the same DOM nodes and leaves all authored properties intact.
  make(30,0); make(31,3,30,0); make(32,1,30,1);
  const btn = root.querySelector("[data-lb=Button]");
  const nativeColor = getComputedStyle(btn).backgroundColor;
  const otherRoot = document.createElement("div");
  document.body.append(otherRoot);
  const otherStatus = document.createElement("p");
  const other = bridge(otherRoot, otherStatus, {global:[],css:{},scoped:{}});
  other.apply(1,"create","",3); other.apply(1,"place","0",0);
  const palette = scheme => "--lb-theme-primary:" + (scheme === "dark" ? "rgb(208,188,255)" : "rgb(103,80,164)") +
    ";--lb-theme-on-primary:" + (scheme === "dark" ? "rgb(56,30,114)" : "white") +
    ";--lb-theme-surface:white;--lb-theme-on-surface:black;--lb-theme-surface-container:#eee;" +
    "--lb-theme-body-size:16px;--lb-theme-label-size:14px;--lb-theme-radius-large:24px;" +
    "--lb-theme-hover-opacity:8%;--lb-theme-pressed-opacity:12%;--lb-theme-scheme:" + scheme + ";";
  adapter.apply(0,"theme",palette("light"),0);
  expect(getComputedStyle(btn).backgroundColor === "rgb(103, 80, 164)", "theme palette not applied");
  expect(getComputedStyle(otherRoot.firstElementChild).backgroundColor === nativeColor, "theme escaped host");
  btn.focus();
  adapter.apply(0,"theme",palette("dark"),1);
  expect(document.activeElement === btn && root.querySelector("[data-lb=Button]") === btn, "lost focus or identity");
  expect(getComputedStyle(btn).backgroundColor === "rgb(208, 188, 255)", "dark palette not applied");
  const authored = document.createElement("style");
  authored.textContent = "[data-lb=Button] { background: red; border-radius: 3px; }";
  document.head.append(authored);
  expect(getComputedStyle(btn).backgroundColor === "rgb(255, 0, 0)" && getComputedStyle(btn).borderRadius === "3px", "author cascade");
  adapter.apply(0,"theme","",2);
  expect(!root.hasAttribute("data-lb-theme") && getComputedStyle(btn).backgroundColor === "rgb(255, 0, 0)", "theme reset or author styles lost");
  authored.remove();
  expect(getComputedStyle(btn).backgroundColor === nativeColor, "native appearance not restored");
  adapter.apply(0,"theme",palette("light"),0);
  adapter.apply(0,"reset","",0);
  expect(!root.hasAttribute("data-lb-theme") && !root.style.getPropertyValue("--lb-theme-primary"), "theme leaked across root reset");
  document.getElementById("result").textContent="SEMANTIC_DOM_PASSED";
</script></body></html>`;
  const path = join(workspace, "test.html");
  writeFileSync(path, html);
  const result = spawnSync(browser, ["--headless=new","--disable-gpu",
    "--no-first-run","--disable-background-networking","--user-data-dir="+join(workspace,"profile"),
    "--dump-dom",pathToFileURL(path).href], {encoding:"utf8",timeout:30000,maxBuffer:2**20});
  assert.equal(result.status, 0, result.stderr);
  assert.match(result.stdout, /<output id="result">SEMANTIC_DOM_PASSED<\/output>/);
  console.log("Semantic elements, host root, DOM retention, theme selection and CSS precedence passed");
} finally {
  rmSync(workspace,{recursive:true,force:true});
}
