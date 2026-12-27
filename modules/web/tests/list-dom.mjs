// Exercise the real DOM adapter independently from the WASM compiler.
import {spawnSync} from "node:child_process";
import {mkdtempSync, readFileSync, writeFileSync, rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {pathToFileURL} from "node:url";
import assert from "node:assert/strict";

const browser = process.argv[2] || "chromium";
const workspace = mkdtempSync(join(tmpdir(), "ladybyte-list-"));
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
  make(101,45);  // ol
  make(102,46,101,0); adapter.apply(102,"text","First",0);
  make(103,46,101,1); adapter.apply(103,"text","Second",0);
  make(104,44,103,0); make(105,46,104,0); adapter.apply(105,"text","Nested",0);
  make(106,47); make(107,46,106,0); adapter.apply(107,"text","Menu item",0);
  make(108,48); make(109,49,108,0); adapter.apply(109,"text","Term",0);
  make(110,50,108,1); adapter.apply(110,"text","Definition",0);
  const ol = root.querySelector("ol"), item = ol.firstElementChild;
  expect(ol.children.length===2 && item.localName==="li","list DOM tags");
  expect(getComputedStyle(item).display==="list-item","browser-native marker");
  expect(getComputedStyle(item).listStyleType==="decimal","ordered marker");
  expect(getComputedStyle(ol.querySelector("ul li")).listStyleType==="disc","nested marker");
  expect(root.querySelector("menu > li").textContent==="Menu item","list menu");
  expect(root.querySelector("dl > dt").textContent==="Term"
    && root.querySelector("dl > dd").textContent==="Definition","description grouping");
  adapter.apply(101,"css","direction:rtl;list-style-type:upper-alpha",0);
  expect(getComputedStyle(item).direction==="rtl"
    && getComputedStyle(item).listStyleType==="upper-alpha","RTL marker CSS");
  adapter.apply(101,"css","list-style-type:none",0);
  expect(getComputedStyle(item).listStyleType==="none","hidden marker CSS");
  adapter.apply(103,"place","101",0);
  expect(ol.children[1]===item,"keyed row repositioning");
  let rejected=false;
  try { make(111,2,101,0); } catch { rejected=true; }
  expect(rejected && ol.children.length===2,"invalid child must not move DOM");
  rejected=false;
  try { make(112,46); } catch { rejected=true; }
  expect(rejected,"orphan li rejected");
  // The actual browser DOM retains markers, CSS, Ruby and interactive
  // anchors together inside a nested semantic list.
  adapter.apply(101,"boundary","",1);
  adapter.apply(101,"scopeInline","ol {list-style-type:decimal} ul {list-style-type:square} a {color:green;font-size:28px} rt {color:blue}",0);
  adapter.apply(101,"finishScope","",0);
  adapter.apply(101,"css","direction:rtl",0);
  make(113,39,105,0);
  const activations = [];
  adapter.attach({_lb_event:(...args)=>activations.push(args),_lb_flush:()=>{},_lb_viewport:()=>{}});
  adapter.apply(113,"richBegin","",0);
  adapter.apply(113,"richOpen","a",0);
  adapter.apply(113,"richAttr","href\\n/lesson",0);
  adapter.apply(113,"richAttr","style\\n--reading:#123456",0);
  adapter.apply(113,"richOpen","ruby",0);
  adapter.apply(113,"richText","漢",0);
  adapter.apply(113,"richOpen","rt",0);
  adapter.apply(113,"richAttr","style\\nfont-size:12px;color:var(--reading)",0);
  adapter.apply(113,"richText","かん",0);
  adapter.apply(113,"richClose","",0);
  adapter.apply(113,"richClose","",0);
  adapter.apply(113,"richClose","",0);
  adapter.apply(113,"richCommit","",0);
  const inlineLink = ol.querySelector("li ul li p a"), annotation = inlineLink.querySelector("ruby rt");
  expect(getComputedStyle(ol.querySelector("ul li")).listStyleType==="square","nested styled marker");
  expect(getComputedStyle(inlineLink).color==="rgb(0, 128, 0)" && getComputedStyle(inlineLink).fontSize==="28px","scoped anchor style");
  expect(getComputedStyle(annotation).color==="rgb(18, 52, 86)" && getComputedStyle(annotation).fontSize==="12px","inline reading style");
  const rubyBounds = inlineLink.querySelector("ruby").getBoundingClientRect();
  const rtBounds = annotation.getBoundingClientRect();
  expect(rubyBounds.width>0 && rtBounds.width>0 && rtBounds.y<=rubyBounds.y,"actual ruby layout");
  inlineLink.focus();
  expect(document.activeElement===inlineLink,"nested link keyboard focus");
  annotation.dispatchEvent(new MouseEvent("click",{bubbles:true,cancelable:true}));
  expect(JSON.stringify(activations)==="[[113,10,0]]","nested reading activates link");
  document.getElementById("result").textContent="LIST_DOM_PASSED";
</script></body></html>`;
  const path = join(workspace, "test.html");
  writeFileSync(path, html);
  const result = spawnSync(browser, ["--headless=new","--disable-gpu",
    "--no-first-run","--disable-background-networking","--user-data-dir="+join(workspace,"profile"),
    "--dump-dom",pathToFileURL(path).href], {encoding:"utf8",timeout:30000,maxBuffer:2**20});
  assert.equal(result.status, 0, result.stderr);
  assert.match(result.stdout, /<output id="result">LIST_DOM_PASSED<\/output>/);
  console.log("Semantic lists, markers, RTL and validation passed");
} finally {
  rmSync(workspace,{recursive:true,force:true});
}
