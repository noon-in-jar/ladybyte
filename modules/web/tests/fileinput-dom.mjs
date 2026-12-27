// Test the real DOM file-picker projection without the WASM compiler.
import {spawnSync} from "node:child_process";
import {mkdtempSync, readFileSync, writeFileSync, rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {pathToFileURL} from "node:url";
import assert from "node:assert/strict";
const browser=process.argv[2]||"chromium";
const workspace=mkdtempSync(join(tmpdir(),"ladybyte-files-"));
try {
  const script=readFileSync(new URL("../dom.js",import.meta.url),"utf8").replace(/window\.ladybyte = mountLadybyte\([^\n]*\);/,"");
  const path=join(workspace,"test.html");
  writeFileSync(path,`<!doctype html><div id="app"></div><p id="status"></p><output id="result">FAILED</output>
<script>${script}</script>
<script>
(async()=>{
 const expect=(value,message)=>{if(!value)throw Error(message);};
 const root=document.getElementById("app"), events=[];
 const adapter=bridge(root,document.getElementById("status"),{global:[],css:{},images:{},scoped:{}});
 const grants=[];
 adapter.attach({_lb_event:(id,event,value)=>{
   events.push([id,event,value]);
   if(event===19){const files=adapter.takeFileSelection(id);if(files)for(const f of files)grants.push(adapter.retainFile(f));}
 },_lb_flush:()=>{},_lb_viewport:()=>{}});
 adapter.apply(100,"create","",0);adapter.apply(100,"place","0",0);
 adapter.apply(101,"create","",78);adapter.apply(101,"place","100",0);
 adapter.apply(101,"fileAccept",".txt,text/plain",0);
 adapter.apply(101,"fileMultiple","",1);
 const input=root.querySelector("input");
 expect(input.type==="file"&&input.multiple&&input.accept===".txt,text/plain","real file input configuration");
 const dt=new DataTransfer();
 dt.items.add(new File([new Uint8Array([0,1,255,42])],"نمونه.txt",{type:"text/plain"}));
 dt.items.add(new File(["second"],"second.txt",{type:"text/plain"}));
 input.files=dt.files;input.dispatchEvent(new Event("change",{bubbles:true}));
 expect(events.length===1&&events[0][1]===19&&grants.length===2,"one multi-selection event");
 expect(adapter.fileMetadata(grants[0]).name==="نمونه.txt"&&adapter.fileMetadata(grants[0]).size===4,"metadata");
 input.dispatchEvent(new Event("cancel"));expect(events.length===2,"cancellation event");
 adapter.apply(101,"fileClear","",0);expect(input.files.length===0&&events.length===2,"silent clear");
 input.dispatchEvent(new Event("click",{bubbles:true}));
 adapter.apply(101,"fileClear","",0);
 input.files=dt.files;input.dispatchEvent(new Event("change",{bubbles:true}));
 expect(events.length===2&&input.files.length===0,"clear invalidates outstanding picker result");
 const bytes=await adapter.fileRead(grants[0],1,2);
 expect(bytes.length===2&&bytes[0]===1&&bytes[1]===255,"retained bounded read after clear");
 adapter.apply(101,"remove","",0);
 expect((await adapter.fileRead(grants[0],3,1))[0]===42,"retained read after unmount");
 let blocked=false;try{await adapter.fileRead(grants[0],0,1048577);}catch(_){blocked=true;}
 expect(blocked,"bounded read");
 adapter.releaseFile(grants[0]);
 blocked=false;try{adapter.fileMetadata(grants[0]);}catch(_){blocked=true;}
 expect(blocked,"released file cannot be re-read");
 adapter.releaseFile(grants[1]);document.getElementById("result").textContent="FILEINPUT_DOM_PASSED";
 })().catch(error=>document.getElementById("result").textContent=String(error));
 </script>`);
  const result=spawnSync(browser,["--headless=new","--disable-gpu","--no-first-run",
    "--disable-background-networking","--virtual-time-budget=5000","--user-data-dir="+join(workspace,"profile"),
    "--dump-dom",pathToFileURL(path).href],{encoding:"utf8",timeout:30000,maxBuffer:2**20});
  assert.equal(result.status,0,result.stderr);
  assert.match(result.stdout,/<output id="result">FILEINPUT_DOM_PASSED<\/output>/);
  console.log("File chooser projection, selection/cancellation, retained bounded read and grant release passed");
} finally {rmSync(workspace,{recursive:true,force:true});}
