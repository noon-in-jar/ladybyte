// Exercise the real DOM adapter independently from the WASM compiler.
import {spawnSync} from "node:child_process";
import {mkdtempSync, readFileSync, writeFileSync, rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {pathToFileURL} from "node:url";
import assert from "node:assert/strict";

const browser = process.argv[2] || "chromium";
const workspace = mkdtempSync(join(tmpdir(), "ladybyte-overlays-"));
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
    if(event===18)adapter.apply(id,"visible","",0);
  },_lb_flush:()=>{},_lb_viewport:()=>{}});
  make(100,0);
  make(101,3,100,0); adapter.apply(101,"text","Open",0);
  make(102,76,100,1);make(103,8,102,0);adapter.apply(103,"textValue","retained",0);
  make(104,77,100,2);make(105,3,104,0);adapter.apply(105,"text","Close",0);
  const anchor=root.querySelector("button"),popup=root.querySelector("[data-lb=Popup]"),dialog=root.querySelector("dialog"),editor=popup.querySelector("input");
  const opts=(placement,anchor,modal,outside,escape,focus)=>[placement,0,0,4,0,0,0,0,0,anchor,1,1,0,0,0,0,1,1,0,modal,outside,escape,0,focus].join(" ");
  adapter.apply(102,"overlayOptions",opts(0,101,0,1,1,0),0);
  adapter.apply(104,"overlayOptions",opts(4,0,1,0,1,1),0);
  adapter.apply(102,"visible","",0);adapter.apply(104,"visible","",0);
  adapter.apply(100,"boundary","",1);
  adapter.apply(100,"scopeInline","Popup:popover-open {padding:12px} Popup:open {padding:99px} Dialog:open {padding:17px} Dialog[open] {border-radius:21px} Dialog:modal {border-radius:23px; --scrim:#12345680;color:orchid;background-color:currentColor} Dialog:modal::backdrop {background-color:currentColor;color:var(--scrim)} Dialog.inherited::backdrop {background-color:inherit;color:tomato} :scope:has(> Popup:popover-open) {color:#123456}",0);
  adapter.apply(100,"finishScope","",0);
  const normalHeight=root.firstElementChild.getBoundingClientRect().height;
  anchor.focus();adapter.apply(102,"visible","",1);
  queueMicrotask(()=>{
    expect(popup.matches(":popover-open"),"real top layer popover");
    expect(getComputedStyle(popup).paddingLeft==="12px"&&getComputedStyle(root.firstElementChild).color==="rgb(18, 52, 86)","popover selector and relational state");
    expect(popup.getBoundingClientRect().top>=anchor.getBoundingClientRect().bottom-1,"anchored geometry");
    expect(root.firstElementChild.getBoundingClientRect().height===normalHeight,"no normal flow growth");
    document.dispatchEvent(new KeyboardEvent("keydown",{key:"Escape",bubbles:true,cancelable:true}));
    expect(!popup.matches(":popover-open")&&events[0][2]===2,"Escape closes popup through C++");
    expect(getComputedStyle(popup).paddingLeft!=="12px","closed popover style invalidated");
    expect(document.activeElement===anchor,"focus restored");
    adapter.apply(102,"visible","",1);
    queueMicrotask(()=>{
      expect(editor.value==="retained","same native editor retained");
      anchor.dispatchEvent(new PointerEvent("pointerdown",{clientX:-1,clientY:-1,bubbles:true,cancelable:true}));
      expect(!popup.matches(":popover-open")&&events[1][2]===1,"outside press closes popup");
      adapter.apply(104,"visible","",1);
      queueMicrotask(()=>{
        expect(dialog.open&&dialog.matches(":modal"),"real modal dialog");
        expect(getComputedStyle(dialog).paddingLeft==="17px"&&getComputedStyle(dialog).borderRadius==="23px","dialog open and modal selectors");
        expect(dialog.contains(document.activeElement),"modal focus");
        const scrim=document.createElement("div");scrim.style.color="#12345680";
        expect(getComputedStyle(dialog,"::backdrop").backgroundColor===scrim.style.color,"backdrop inherits custom property and follows its own foreground");
        adapter.apply(104,"classes","inherited",0);
        expect(getComputedStyle(dialog,"::backdrop").backgroundColor==="rgb(255, 99, 71)","backdrop inherits symbolic computed background");
        adapter.apply(104,"classes","",0);
        document.dispatchEvent(new KeyboardEvent("keydown",{key:"Escape",bubbles:true,cancelable:true}));
        expect(!dialog.open&&events[2][2]===2,"modal Escape");
        expect(getComputedStyle(dialog).paddingLeft!=="17px"&&getComputedStyle(dialog).borderRadius!=="23px","dialog state invalidated");
        make(106,73,100,3);make(107,74,106,0);make(108,76,106,1);
        adapter.apply(108,"overlayOptions",opts(4,0,0,1,1,0),0);
        adapter.apply(108,"visible","",1);
        const nested=root.querySelector("details [data-lb=Popup]");
        queueMicrotask(()=>{
          expect(!nested.matches(":popover-open"),"closed disclosure blocks top-layer descendants");
          adapter.apply(106,"disclosureOpen","",1);
          queueMicrotask(()=>{
            expect(nested.matches(":popover-open"),"open disclosure permits presentation");
            adapter.apply(106,"disclosureOpen","",0);
            queueMicrotask(()=>{
              expect(!nested.matches(":popover-open"),"disclosure collapse hides presented overlay");
              // The C++ retained model dismisses the popup with ParentClosed.
              adapter.apply(108,"visible","",0);
              adapter.apply(106,"disclosureOpen","",1);
              queueMicrotask(()=>{
                expect(!nested.matches(":popover-open"),"dismissed popup never resurrects on reopening");
                document.getElementById("result").textContent="OVERLAY_DOM_PASSED";
              });
            });
          });
        });
      });
    });
  });
</script></body></html>`;
  const path = join(workspace, "test.html");
  writeFileSync(path, html);
  const result = spawnSync(browser, ["--headless=new","--disable-gpu",
    "--no-first-run","--disable-background-networking","--user-data-dir="+join(workspace,"profile"),
    "--dump-dom",pathToFileURL(path).href], {encoding:"utf8",timeout:30000,maxBuffer:2**20});
  assert.equal(result.status, 0, result.stderr);
  assert.match(result.stdout, /<output id="result">OVERLAY_DOM_PASSED<\/output>/);
  console.log("Overlay model, top layer, modal focus and dismissal passed");
} finally {
  rmSync(workspace,{recursive:true,force:true});
}
