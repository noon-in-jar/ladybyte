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
  for (const [i, kind] of [5,6,8,9,10,11,12,13,14,15,16].entries()) make(40+i,kind,30,i+2);
  const check = root.querySelector("[data-lb=CheckBox]");
  const radio = root.querySelector("[data-lb=RadioButton]");
  const toggle = root.querySelector("[data-lb=Switch]");
  const field = root.querySelector("[data-lb=TextInput]");
  const spin = root.querySelector("[data-lb=SpinBox]");
  const slider = root.querySelector("[data-lb=Slider]");
  const progress = root.querySelector("[data-lb=ProgressBar]");
  const select = root.querySelector("[data-lb=Select]");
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
    "--lb-theme-radius-small:8px;--lb-theme-spacing:8px;--lb-theme-control-height:40px;" +
    "--lb-theme-outline:#79747e;--lb-theme-outline-variant:#cac4d0;--lb-theme-on-surface-variant:#49454f;" +
    "--lb-theme-primary-container:#eaddff;--lb-theme-on-primary-container:#21005d;" +
    "--lb-theme-disabled-content-opacity:38%;--lb-theme-disabled-container-opacity:12%;" +
    "--lb-theme-hover-opacity:8%;--lb-theme-pressed-opacity:12%;--lb-theme-scheme:" + scheme + ";";
  adapter.apply(0,"theme",palette("light"),0);
  expect(getComputedStyle(btn).backgroundColor === "rgb(103, 80, 164)", "theme palette not applied");
  expect(getComputedStyle(otherRoot.firstElementChild).backgroundColor === nativeColor, "theme escaped host");
  expect(getComputedStyle(field).borderRadius === "8px" && getComputedStyle(field).minHeight === "40px", "field treatment");
  expect(getComputedStyle(select).borderRadius === "8px" && getComputedStyle(spin).borderRadius === "8px", "choice/stepper treatment");
  expect(getComputedStyle(slider).accentColor === "rgb(103, 80, 164)", "range accent");
  adapter.apply(41,"value","",0);
  expect(progress.hasAttribute("value") && progress.position === 0 && getComputedStyle(progress).height === "4px", "zero progress");
  const labelColor = getComputedStyle(check).color;
  adapter.apply(44,"checked","",1);
  adapter.apply(45,"checked","",1);
  adapter.apply(46,"checked","",1);
  expect(getComputedStyle(check,"::before").backgroundColor === "rgb(103, 80, 164)", "checked fill");
  expect(getComputedStyle(check).color === labelColor, "checked text color changed");
  expect(getComputedStyle(radio,"::before").borderColor === "rgb(103, 80, 164)", "radio indicator");
  expect(getComputedStyle(toggle,"::before").backgroundImage.includes("rgb(255, 255, 255)"), "switch thumb");
  adapter.apply(30,"enabled","",0);
  expect(getComputedStyle(check).color !== labelColor, "ancestor disabled state");
  adapter.apply(30,"enabled","",1);
  expect(getComputedStyle(check).color === labelColor, "disabled state restored");
  expect(getComputedStyle(check,"::before").backgroundColor === "rgb(103, 80, 164)", "checked state retained");

  btn.focus();
  adapter.apply(0,"theme",palette("dark"),1);
  expect(document.activeElement === btn && root.querySelector("[data-lb=Button]") === btn, "lost focus or identity");
  expect(getComputedStyle(btn).backgroundColor === "rgb(208, 188, 255)", "dark palette not applied");
  expect(getComputedStyle(check,"::before").backgroundColor === "rgb(208, 188, 255)", "dark checked indicator");
  const authored = document.createElement("style");
  authored.textContent = "[data-lb=Button] { background: red; border-radius: 3px; } [data-lb=TextInput] { color: red; border-radius: 2px; min-height: 10px; }";
  document.head.append(authored);
  expect(getComputedStyle(btn).backgroundColor === "rgb(255, 0, 0)" && getComputedStyle(btn).borderRadius === "3px", "author cascade");
  expect(getComputedStyle(field).color === "rgb(255, 0, 0)" && getComputedStyle(field).borderRadius === "2px" && getComputedStyle(field).minHeight === "10px", "field author cascade");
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
