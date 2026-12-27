// Actual drawing and input projection in a browser, independent from the WASM compiler.
import {spawnSync} from "node:child_process";
import {mkdtempSync,readFileSync,writeFileSync,rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {pathToFileURL} from "node:url";
import assert from "node:assert/strict";
const browser=process.argv[2]||"chromium";
const workspace=mkdtempSync(join(tmpdir(),"ladybyte-canvas-"));
try {
  const script=readFileSync(new URL("../dom.js",import.meta.url),"utf8").replace(/window\.ladybyte = mountLadybyte\([^\n]*\);/,"");
  const styles=readFileSync(new URL("../index.html",import.meta.url),"utf8").match(/<style>[\s\S]*?<\/style>/)[0];
  const html=`<!doctype html><html>${styles}<body>
<div id="app"></div><p id="status"></p><output id="result">FAILED</output>
<script>${script}</script>
<script>
(async()=>{
 const expect=(ok,message)=>{if(!ok)throw Error(message);};
 const root=document.getElementById("app"), events=[],frames=[];
 const adapter=bridge(root,document.getElementById("status"),{global:[],css:{},images:{},scoped:{}});
 const paint=(c,mode=0)=>[c,1,mode,0,1,0,0,0,[],null];
 const red=paint([255,0,0,255]),blue=paint([0,0,255,255]),green=paint([0,255,0,255]);
 const frame=[[[2,1,"ffff0000ff00ff00"]],[
   [5,0,0,100,60,0,red],[0],[4,10,10,20,20],[2,5,5],[5,0,0,35,35,0,blue],[1],
   [5,45,5,15,15,0,paint([0,255,0,128],1)],
   [8,0,0,0,2,1,50,30,40,20,1,0],
   [6,30,35,15,15,green],
   [7,[[0,5,45,0,0,0,0],[1,15,45,0,0,0,0],[1,10,55,0,0,0,0],[3,0,0,0,0,0,0]],blue]
 ]];
 adapter.attach({_lb_event:()=>{},_lb_viewport:()=>{},_lb_flush:()=>{},
   _lb_canvas_measure:(id,w,h)=>{adapter.apply(id,"canvasNaturalWidth","",100);adapter.apply(id,"canvasNaturalHeight","",60);},
   _lb_canvas_frame:(id,w,h,x,y)=>{frames.push([id,w,h,x,y]);adapter.apply(id,"canvasFrame",JSON.stringify(frame),0);},
   _lb_canvas_input:(...data)=>events.push(data)});
 adapter.apply(101,"create","",79);adapter.apply(101,"place","0",0);
 adapter.apply(101,"css","width:100px;height:60px",0);
 const canvas=root.querySelector("canvas");
 expect(canvas&&canvas.dataset.lb==="Canvas","real canvas element");
 for(let i=0;i<8;i++)await new Promise(r=>requestAnimationFrame(r));
 expect(frames.length>0&&frames.at(-1)[1]===100&&frames.at(-1)[2]===60,"logical measure/paint dimensions");
 const ctx=canvas.getContext("2d"),scale=canvas.width/100;
 const pixel=(x,y)=>Array.from(ctx.getImageData(Math.floor(x*scale),Math.floor(y*scale),1,1).data);
 expect(pixel(2,2).join()==="255,0,0,255","outside clip retained");
 expect(pixel(20,20).join()==="0,0,255,255","translated clipped rect");
 expect(pixel(35,20).join()==="255,0,0,255","clip excludes outside");
 expect(pixel(50,10).join()==="0,255,0,128","source replacement confined to shape");
 expect(pixel(55,40).join()==="255,0,0,255"&&pixel(85,40).join()==="0,255,0,255","nearest sprite sampling");
 expect(pixel(37,42).join()==="0,255,0,255","ellipse");
 expect(pixel(10,48).join()==="0,0,255,255","path");
 const r=canvas.getBoundingClientRect();
 canvas.dispatchEvent(new PointerEvent("pointerdown",{pointerId:1,isPrimary:true,button:0,clientX:r.x+6,clientY:r.y+7,bubbles:true}));
 canvas.dispatchEvent(new PointerEvent("pointerup",{pointerId:1,isPrimary:true,button:0,clientX:r.x+6,clientY:r.y+7,bubbles:true}));
 expect(events.some(e=>e[1]===1&&e[2]-e[9]===6&&e[3]-e[10]===7),"pointer and content origin");
 expect(events.filter(e=>e[1]===2).length===1,"one release");
 adapter.apply(101,"enabled","",0);
 const before=events.filter(e=>e[1]===1).length;
 canvas.dispatchEvent(new PointerEvent("pointerdown",{pointerId:2,isPrimary:true,button:0,bubbles:true}));
 expect(events.filter(e=>e[1]===1).length===before,"disabled input ignored");
 adapter.apply(101,"remove","",0);
 expect(!canvas.isConnected,"canvas unmounted");
 document.getElementById("result").textContent="CANVAS_DOM_PASSED";
})().catch(error=>document.getElementById("result").textContent=String(error));
</script></body></html>`;
  const path=join(workspace,"test.html");writeFileSync(path,html);
  const result=spawnSync(browser,["--headless=new","--disable-gpu","--no-first-run",
    "--disable-background-networking","--virtual-time-budget=5000","--user-data-dir="+join(workspace,"profile"),
    "--dump-dom",pathToFileURL(path).href],{encoding:"utf8",timeout:30000,maxBuffer:2**20});
  assert.equal(result.status,0,result.stderr);assert.match(result.stdout,/<output id="result">CANVAS_DOM_PASSED<\/output>/);
  console.log("Canvas drawing, clipping, sprite sampling and pointer projection passed");
} finally {rmSync(workspace,{recursive:true,force:true});}
