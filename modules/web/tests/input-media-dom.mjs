// Test real Chromium input-capability changes without resizing or opening
// a remote debugging socket. Uses the existing DOM adapter and native
// media-reference probe; DevTools pipe is test-only.
import {spawn,spawnSync} from "node:child_process";
import {mkdtempSync,mkdirSync,readFileSync,writeFileSync,rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {fileURLToPath,pathToFileURL} from "node:url";
import assert from "node:assert/strict";
import {once} from "node:events";

const [browser,probe]=process.argv.slice(2);
assert.ok(browser&&probe,"Expected Chromium and the native media-reference probe");
const workspace=mkdtempSync(join(tmpdir(),"ladybyte-input-media-"));
let child,timeout;
try {
  const resources=join(workspace,"resources"),config=join(workspace,"resources.toml"),site=join(workspace,"site");
  mkdirSync(resources);writeFileSync(config,'[resources]\nroot="resources"\n[[package]]\nname="app"\n');
  writeFileSync(join(resources,"main.css"),`
    @property --input-width {syntax:"<length>";inherits:false;initial-value:13px}
    Panel#target{width:var(--input-width);height:40px}
    @media (pointer:none){@property --input-width{syntax:"<length>";inherits:false;initial-value:15px}}
    @media (pointer:coarse){
      @layer high,low;
      @property --input-width{syntax:"<length>";inherits:false;initial-value:27px}
      Panel#target::before{content:"";display:block;width:12px;height:7px;background-color:green}
    }
    @media (pointer:fine){@property --input-width{syntax:"<length>";inherits:false;initial-value:39px}}
    @layer low{Panel#target{color:red}} @layer high{Panel#target{color:blue}}
    P#rich Span{font-size:17px}
    @media (pointer:coarse){P#rich Span{font-size:23px}}
  `);
  const packed=spawnSync("python3",["-c",
    "import sys;sys.path.insert(0,sys.argv[1]);import bundle;from pathlib import Path;bundle.package(Path(sys.argv[2]),Path(sys.argv[3]),Path(sys.argv[4]),'app://main.css')",
    fileURLToPath(new URL("../",import.meta.url)),config,resources,site],{encoding:"utf8"});
  assert.equal(packed.status,0,packed.stderr);
  const data=JSON.parse(readFileSync(join(site,"resources.json"),"utf8"));
  const script=readFileSync(join(site,"dom.js"),"utf8").replace(/window\.ladybyte = mountLadybyte\([^\n]*\);/,"");
  const page=join(workspace,"test.html");
  writeFileSync(page,`<!doctype html><meta charset=utf-8><body>
    <div id="app"></div><p id="status"></p>
    <script>${script}</script>
    <script>
      const adapter=bridge(document.querySelector("#app"),document.querySelector("#status"),${JSON.stringify(data)});
      adapter.apply(0,"start","",0);
      function node(id,type,name,parent){
        adapter.apply(id,"create","",type);adapter.apply(id,"id",name,0);adapter.apply(id,"place",String(parent),0);
        return document.getElementById(name);
      }
      const target=node(1,0,"target",0),para=node(2,39,"rich",0),span=node(3,18,"span",2);
      const head=node(4,0,"head-child",0),scope=node(5,0,"scope-root",0),inside=node(6,2,"inside",5),outside=node(7,2,"outside",0);
      adapter.apply(0,"headBegin","",0);
      adapter.apply(0,"headStyle",'Label{color:black}'+
        '@media (pointer:coarse){@property --head-pointer{syntax:"<length>";inherits:false;initial-value:11px}}'+
        '#head-child{width:var(--head-pointer,5px);height:20px}',0);
      adapter.apply(0,"headCommit","",0);
      adapter.apply(5,"boundary","",1);
      adapter.apply(5,"scopeInline",'@media (any-pointer:coarse){:scope{padding:9px;& > Label{color:red}}}'+
        '@media (any-pointer:none){:scope{padding:3px;& > Label{color:blue}}}',0);adapter.apply(5,"finishScope","",0);
      window.readInput=()=>{
        const queries=["(pointer)","(pointer:none)","(pointer:coarse)","(pointer:fine)","(hover)","(hover:none)","(hover:hover)",
          "(any-pointer)","(any-pointer:none)","(any-pointer:coarse)","(any-pointer:fine)","(any-hover)","(any-hover:none)","(any-hover:hover)",
          "(pointer:coarse) and (hover:none)","(any-pointer:fine) and (any-pointer:coarse)","not (pointer)","not (hover)","not (any-hover)"];
        const match=q=>matchMedia(q).matches;
        return {w:innerWidth,h:innerHeight,dpr:devicePixelRatio,font:parseFloat(getComputedStyle(document.documentElement).fontSize),
          dark:match("(prefers-color-scheme:dark)"),reduce:match("(prefers-reduced-motion:reduce)"),
          primary:["none","coarse","fine"].find(v=>match("(pointer:"+v+")"))||"unknown",hover:match("(hover:hover)"),
          anyCoarse:match("(any-pointer:coarse)"),anyFine:match("(any-pointer:fine)"),anyHover:match("(any-hover:hover)"),
          results:queries.map(q=>[q,match(q)]),
          width:getComputedStyle(target).width,color:getComputedStyle(target).color,
          before:getComputedStyle(target,"::before").content,rich:getComputedStyle(span).fontSize,
          head:getComputedStyle(head).width,scope:getComputedStyle(scope).paddingTop,
          inside:getComputedStyle(inside).color,outside:getComputedStyle(outside).color};
      };
    </script></body></html>`);
  child=spawn(browser,["--headless=new","--disable-gpu","--no-first-run","--disable-background-networking",
    "--window-size=800,600","--user-data-dir="+join(workspace,"profile"),"--remote-debugging-pipe"],
    {stdio:["ignore","ignore","pipe","pipe","pipe"]});
  let id=0,buffer="",pending=new Map(),errors="";
  child.stderr.setEncoding("utf8");child.stderr.on("data",s=>{errors=(errors+s).slice(-2000);});
  child.stdio[4].setEncoding("utf8");child.stdio[4].on("data",s=>{
    buffer+=s;let end;
    while((end=buffer.indexOf("\0"))>=0){
      const msg=JSON.parse(buffer.slice(0,end));buffer=buffer.slice(end+1);
      const waiter=pending.get(msg.id);
      if(waiter){pending.delete(msg.id);msg.error?waiter.reject(Error(JSON.stringify(msg.error))):waiter.resolve(msg.result);}
    }
  });
  const rejectAll=error=>{for(const waiter of pending.values())waiter.reject(error);pending.clear();};
  child.on("exit",(code,signal)=>rejectAll(Error("Chromium exited: "+code+" "+signal+" "+errors)));
  child.on("error",rejectAll);
  child.stdio[3].on("error",rejectAll);
  function call(method,params={},sessionId){
    const n=++id;
    return new Promise((resolve,reject)=>{
      pending.set(n,{resolve,reject});
      child.stdio[3].write(JSON.stringify({id:n,method,params,...(sessionId?{sessionId}:{})})+"\0");
    });
  }
  timeout=setTimeout(()=>{rejectAll(Error("Chromium input test timed out: "+errors));child.kill();},30000);
  const {targetId}=await call("Target.createTarget",{url:pathToFileURL(page).href});
  const {sessionId}=await call("Target.attachToTarget",{targetId,flatten:true});
  let ready=false;
  for(let i=0;i<100&&!ready;++i){
    try {
      const result=await call("Runtime.evaluate",{expression:"typeof window.readInput==='function'",returnByValue:true},sessionId);
      ready=result.result?.value===true;
    } catch(error) {
      if(!String(error).includes("Execution context was destroyed"))throw error;
    }
    if(!ready)await new Promise(r=>setTimeout(r,20));
  }
  assert.ok(ready,"DOM test did not mount");
  async function snapshot(){
    const result=await call("Runtime.evaluate",{expression:
      "(async()=>{await new Promise(r=>requestAnimationFrame(()=>requestAnimationFrame(r)));return window.readInput()})()",
      returnByValue:true,awaitPromise:true},sessionId);
    assert.ok(!result.exceptionDetails,JSON.stringify(result.exceptionDetails));
    return result.result.value;
  }
  function verify(s){
    const f=v=>v?"1":"0";
    const native=spawnSync(probe,[String(s.w),String(s.h),String(s.dpr),s.dark?"dark":"light",
      s.reduce?"reduce":"no-preference",String(s.font),s.primary,f(s.hover),f(s.anyCoarse),f(s.anyFine),f(s.anyHover)],
      {input:s.results.map(([q])=>q).join("\n")+"\n",encoding:"utf8"});
    assert.equal(native.status,0,native.stderr);
    assert.deepEqual(native.stdout.trim().split("\n"),s.results.map(([,match])=>f(match)));
    const coarse=s.primary==="coarse";
    assert.equal(s.width,coarse?"27px":s.primary==="fine"?"39px":s.primary==="none"?"15px":"13px");
    assert.equal(s.color,coarse?"rgb(255, 0, 0)":"rgb(0, 0, 255)");
    assert.equal(s.before,coarse?'""':"none");assert.equal(s.rich,coarse?"23px":"17px");
    assert.equal(s.head,coarse?"11px":"5px");
    assert.equal(s.scope,s.anyCoarse?"9px":!s.anyFine?"3px":"0px");
    assert.equal(s.inside,s.anyCoarse?"rgb(255, 0, 0)":!s.anyFine?"rgb(0, 0, 255)":"rgb(0, 0, 0)");
    assert.equal(s.outside,"rgb(0, 0, 0)");
  }
  const initial=await snapshot();verify(initial);
  await call("Emulation.setTouchEmulationEnabled",{enabled:true,maxTouchPoints:5},sessionId);
  await call("Emulation.setEmitTouchEventsForMouse",{enabled:true,configuration:"mobile"},sessionId);
  const touch=await snapshot();verify(touch);
  assert.equal(touch.primary,"coarse");assert.equal(touch.anyCoarse,true);assert.equal(touch.hover,false);
  assert.deepEqual([touch.w,touch.h],[initial.w,initial.h],"Touch emulation must not resize the viewport");
  await call("Emulation.setTouchEmulationEnabled",{enabled:false},sessionId);
  await call("Emulation.setEmitTouchEventsForMouse",{enabled:false,configuration:"desktop"},sessionId);
  const restored=await snapshot();verify(restored);
  assert.deepEqual(restored,initial,"Original media and cascade state must be restored");
  console.log("Chromium live input capability changes at fixed viewport:",initial.primary,"→",touch.primary,"→",restored.primary,
    "; native reference, packaged ordinary/rich/generated/registration/layers and runtime Head/scope passed");
} finally {
  clearTimeout(timeout);
  if(child?.pid&&child.exitCode===null&&child.signalCode===null){
    const ended=once(child,"exit").catch(()=>{});
    child.kill();await ended;
  }
  rmSync(workspace,{recursive:true,force:true});
}
