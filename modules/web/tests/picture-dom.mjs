import {spawnSync} from "node:child_process";
import {mkdtempSync,readFileSync,writeFileSync,rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {pathToFileURL} from "node:url";
import assert from "node:assert/strict";
const browser=process.argv[2]||"chromium";
const workspace=mkdtempSync(join(tmpdir(),"ladybyte-picture-"));
try {
  const script=readFileSync(new URL("../dom.js",import.meta.url),"utf8").replace(/window\.ladybyte = mountLadybyte\([^\n]*\);/,"");
  const styles=readFileSync(new URL("../index.html",import.meta.url),"utf8").match(/<style>[\s\S]*?<\/style>/)[0];
  const html=`<!doctype html><html>${styles}<body><div id="app"></div><p id="status"></p><output id="result">FAILED</output>
<script>${script}</script>
<script>
(async()=>{
 const expect=(ok,message)=>{if(!ok)throw Error(message);};
 function sample(color,w,h){const c=document.createElement("canvas");c.width=w;c.height=h;const ctx=c.getContext("2d");ctx.fillStyle=color;ctx.fillRect(0,0,w,h);return c.toDataURL();}
 const wide=sample("red",8,4),tall=sample("blue",4,8),fallback=sample("green",2,2);
 const root=document.getElementById("app"), events=[];
 const adapter=bridge(root,document.getElementById("status"),{global:[],css:{},images:{
  "app://wide.png":wide,"app://tall.png":tall,"app://fallback.png":fallback,"app://broken.png":"data:image/png;base64,AAAA"},scoped:{}});
 adapter.attach({_lb_event:()=>{},_lb_viewport:(...v)=>events.push(v),_lb_flush:()=>{}});
 adapter.apply(1,"create","",80);adapter.apply(1,"place","0",0);
 adapter.apply(1,"css","width:120px;height:80px",0);
 adapter.apply(1,"alt","Responsive image",0);adapter.apply(1,"imageFit","",2);
 const picture=root.querySelector("picture"),img=picture.querySelector("img"),source=picture.querySelector("source");
 const wait=async(test)=>{for(let i=0;i<60;i++){if(test())return;await new Promise(r=>requestAnimationFrame(r));}throw Error("Picture never settled");};
 expect(picture.dataset.lb==="Picture"&&source&&img.alt==="Responsive image","semantic picture and accessible fallback");
 adapter.apply(1,"pictureSources","app://wide.png\\napp://fallback.png",0);
 await wait(()=>img.complete&&img.naturalWidth===8);
 expect(img.currentSrc===wide&&img.getBoundingClientRect().width===120,"wide resource with stable logical box");
 adapter.apply(1,"pictureSources","app://tall.png\\napp://fallback.png",0);
 await wait(()=>img.complete&&img.naturalHeight===8);
 expect(img.currentSrc===tall,"alternative projected in same image view");
 adapter.apply(1,"pictureSources","app://broken.png\\napp://fallback.png",0);
 await wait(()=>img.complete&&img.naturalWidth===2);
 expect(img.currentSrc===fallback,"decode failure advances to fallback");
 adapter.apply(1,"pictureSources","app://broken.png\\napp://fallback.png",0);
 adapter.apply(1,"pictureSources","app://wide.png",0);
 await wait(()=>img.complete&&img.naturalWidth===8);
 expect(img.currentSrc===wide,"stale decode cannot replace a newer image");
 expect(events.length&&events[0].length===7&&events[0][6]>=1,"viewport includes device density");
 adapter.apply(1,"remove","",0);
 expect(!picture.isConnected,"unmounted picture");
 document.getElementById("result").textContent="PICTURE_DOM_PASSED";
})().catch(error=>document.getElementById("result").textContent=String(error));
</script></body></html>`;
 const path=join(workspace,"test.html");writeFileSync(path,html);
 const result=spawnSync(browser,["--headless=new","--disable-gpu","--no-first-run",
    "--disable-background-networking","--virtual-time-budget=5000","--user-data-dir="+join(workspace,"profile"),
    "--dump-dom",pathToFileURL(path).href],{encoding:"utf8",timeout:30000,maxBuffer:2**20});
 assert.equal(result.status,0,result.stderr);assert.match(result.stdout,/<output id="result">PICTURE_DOM_PASSED<\/output>/);
 console.log("Picture selection, decoding fallback and lifecycle passed");
} finally {rmSync(workspace,{recursive:true,force:true});}
