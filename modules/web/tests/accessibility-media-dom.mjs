// Test real Chromium accessibility-preference changes without resizing or opening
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
const workspace=mkdtempSync(join(tmpdir(),"ladybyte-accessibility-media-"));
let child,timeout;
try {
  const resources=join(workspace,"resources"),config=join(workspace,"resources.toml"),site=join(workspace,"site");
  mkdirSync(resources);writeFileSync(config,'[resources]\nroot="resources"\n[[package]]\nname="app"\n');
  writeFileSync(join(resources,"main.css"),`
    @property --segment-width {syntax:"<length>";inherits:false;initial-value:13px}
    Panel#segment-target{width:var(--segment-width);height:17px}
    @media (horizontal-viewport-segments:1){@property --segment-width{syntax:"<length>";inherits:false;initial-value:21px}}
    @media (horizontal-viewport-segments >= 2){@property --segment-width{syntax:"<length>";inherits:false;initial-value:39px}
      Panel#segment-target::before{content:"";display:block;width:12px;height:7px;background-color:green}}
    @media (vertical-viewport-segments:1){Panel#segment-target{height:19px}}
    @media (vertical-viewport-segments >= 2){Panel#segment-target{height:29px}}
    @property --display-width {syntax:"<length>";inherits:false;initial-value:13px}
    Panel#display-target{width:var(--display-width);height:17px}
    @media (grid:0){@property --display-width{syntax:"<length>";inherits:false;initial-value:21px}}
    @media (grid){@property --display-width{syntax:"<length>";inherits:false;initial-value:39px}
      Panel#display-target::before{content:"";display:block;width:12px;height:7px;background-color:green}}
    @media (scan:progressive){Panel#display-target{height:19px}}
    @media (scan:interlace){Panel#display-target{height:29px}}
    @media not (scan){Panel#display-target{height:43px}}
    @property --update-width {syntax:"<length>";inherits:false;initial-value:13px}
    Panel#update-target{width:var(--update-width);height:17px}
    @media (update:slow){@property --update-width{syntax:"<length>";inherits:false;initial-value:27px}}
    @media (update:fast){@property --update-width{syntax:"<length>";inherits:false;initial-value:39px}
      Panel#update-target::before{content:"";display:block;width:12px;height:7px;background-color:green}}
    @media not (update){Panel#update-target{height:91px}}
    @property --overflow-width {syntax:"<length>";inherits:false;initial-value:13px}
    Panel#overflow-target{width:var(--overflow-width);height:17px}
    @media (overflow-block:scroll){@property --overflow-width{syntax:"<length>";inherits:false;initial-value:27px}
      Panel#overflow-target::before{content:"";display:block;width:12px;height:7px;background-color:green}}
    @media (overflow-block:paged){@property --overflow-width{syntax:"<length>";inherits:false;initial-value:39px}}
    @media (overflow-inline:scroll){Panel#overflow-target{height:91px}}
    @media not (overflow-inline){Panel#overflow-target{height:29px}}
    @property --input-width {syntax:"<length>";inherits:false;initial-value:13px}
    Panel#target{width:var(--input-width);height:40px}
    @media (prefers-contrast:no-preference){@property --input-width{syntax:"<length>";inherits:false;initial-value:15px}}
    @media (prefers-contrast:more){
      @layer high,low;
      @property --input-width{syntax:"<length>";inherits:false;initial-value:27px}
      Panel#target::before{content:"";display:block;width:12px;height:7px;background-color:green}
    }
    @media (prefers-contrast:less){@property --input-width{syntax:"<length>";inherits:false;initial-value:39px}}
    @media (prefers-contrast:custom){@property --input-width{syntax:"<length>";inherits:false;initial-value:45px}}
    @layer low{Panel#target{color:red}} @layer high{Panel#target{color:blue}}
    P#rich Span{font-size:17px}
    @media (prefers-reduced-transparency:reduce){P#rich Span{font-size:23px}}
    Panel#forced-auto,Panel#forced-optout{width:19px;color:rgb(200,20,30);background-color:rgb(10,200,30)}
    Panel#forced-optout{forced-color-adjust:none}
    Panel#forced-preserve{forced-color-adjust:preserve-parent-color;background-color:rgb(21,43,65)}
    Panel#forced-inherited{background-color:rgb(21,43,65)}
    Panel#forced-reset{forced-color-adjust:auto;background-color:rgb(21,43,65)}
    @media (forced-colors:active){Panel#forced-auto,Panel#forced-optout{width:37px}}
    @media (forced-colors:none){Panel#forced-auto,Panel#forced-optout{width:23px}}
    Panel#canvas-reference{color:CanvasText;background-color:Canvas}
    Panel#forced-auto::before{content:"";forced-color-adjust:var(--pseudo-adjust,none);color:inherit;background-color:rgb(1,2,3)}
    Panel#forced-auto::after{content:"";forced-color-adjust:preserve-parent-color;color:inherit;background-color:rgb(1,2,3)}
    Panel#forced-optout::before{content:"";forced-color-adjust:initial;color:inherit}
    Li#forced-marker,TextInput#forced-hint,TextInput#reset-hint,Dialog#forced-dialog{color:rgb(200,20,30)}
    Li#forced-marker::marker{forced-color-adjust:none;color:rgb(20,40,60)}
    TextInput#forced-hint::placeholder{forced-color-adjust:none;color:inherit}
    TextInput#reset-hint{forced-color-adjust:none}
    TextInput#reset-hint::placeholder{forced-color-adjust:auto;color:inherit}
    Dialog#forced-dialog::backdrop{forced-color-adjust:none;color:inherit;background-color:currentColor}
    TextInput#gray-reference::placeholder{color:GrayText}
    Button#semantic-button,Button#semantic-disabled,TextInput#semantic-field{color:inherit;background-color:rgb(10,200,30)}
    Button#semantic-system{color:LinkText;background-color:rgb(10,200,30)}
    Panel#button-reference{color:ButtonText;background-color:ButtonFace}
    Panel#field-reference{color:FieldText;background-color:Field}
    Panel#link-reference{color:LinkText;background-color:ButtonFace}
    Panel#disabled-reference{color:GrayText}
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
      const forced=node(8,0,"forced-auto",0),optout=node(9,0,"forced-optout",0),palette=node(10,0,"canvas-reference",0);
      const preserve=node(11,0,"forced-preserve",8),inherited=node(12,0,"forced-inherited",9),reset=node(13,0,"forced-reset",9);
      const list=node(14,44,"marker-list",0),marker=node(15,46,"forced-marker",14);
      const hint=node(16,8,"forced-hint",0),resetHint=node(17,8,"reset-hint",0),grayReference=node(18,8,"gray-reference",0);
      const dialog=node(19,77,"forced-dialog",0);
      const semanticButton=node(20,3,"semantic-button",8),semanticDisabled=node(21,3,"semantic-disabled",8);
      const semanticField=node(22,8,"semantic-field",8),semanticSystem=node(23,3,"semantic-system",8);
      const buttonReference=node(24,0,"button-reference",0),fieldReference=node(25,0,"field-reference",0);
      const linkReference=node(26,0,"link-reference",0),disabledReference=node(27,0,"disabled-reference",0);
      const updateTarget=node(28,0,"update-target",0),overflowTarget=node(29,0,"overflow-target",0);
      const segmentTarget=node(30,0,"segment-target",0),displayTarget=node(31,0,"display-target",0);
      semanticDisabled.disabled=true;
      hint.placeholder="Hint";resetHint.placeholder="Reset hint";grayReference.placeholder="Gray";
      dialog.showModal();
      adapter.apply(0,"headBegin","",0);
      adapter.apply(0,"headStyle",'Label{color:black}'+
        '@media (prefers-contrast:more){@property --head-pointer{syntax:"<length>";inherits:false;initial-value:11px}}'+
        '#head-child{width:var(--head-pointer,5px);height:20px}',0);
      adapter.apply(0,"headCommit","",0);
      adapter.apply(5,"boundary","",1);
      adapter.apply(5,"scopeInline",'@media (prefers-reduced-transparency:reduce){:scope{padding:9px;& > Label{color:red}}}'+
        '@media (prefers-reduced-transparency:no-preference){:scope{padding:3px;& > Label{color:blue}}}',0);adapter.apply(5,"finishScope","",0);
      window.readSegments=()=>{
        const match=q=>matchMedia(q).matches;
        const features=["horizontal-viewport-segments","vertical-viewport-segments"];
        const counts=features.map(f=>[1,2,3].find(n=>match("("+f+":"+n+")"))||"unknown");
        const queries=features.flatMap(f=>["("+f+")","not ("+f+")","("+f+":1)","("+f+":2)","("+f+":3)",
          "("+f+" >= 2)","(0 < "+f+" <= 3)","not ("+f+":-1)"]);
        queries.push("(horizontal-viewport-segments:2) and (vertical-viewport-segments:1)",
          "(horizontal-viewport-segments:1) and (vertical-viewport-segments:2)");
        return {counts,w:innerWidth,h:innerHeight,dpr:devicePixelRatio,
          font:parseFloat(getComputedStyle(document.documentElement).fontSize),
          width:getComputedStyle(segmentTarget).width,height:getComputedStyle(segmentTarget).height,
          before:getComputedStyle(segmentTarget,"::before").content,results:queries.map(q=>[q,match(q)])};
      };
      window.readUpdate=()=>{
        const queries=["(update)","not (update)","(update:none)","(update:slow)","(update:fast)",
          "not (update:none)","not (update:slow)","not (update:fast)","screen and (update:fast)",
          "print and (update:none)","not (min-update:fast)","not (update = fast)",
          "(overflow-block)","not (overflow-block)","(overflow-block:none)","(overflow-block:scroll)","(overflow-block:paged)",
          "(overflow-inline)","not (overflow-inline)","(overflow-inline:none)","(overflow-inline:scroll)",
          "not (overflow-inline:paged)","not (min-overflow-block:scroll)","not (overflow-inline = scroll)",
          "(grid)","not (grid)","(grid:0)","(grid:1)","(grid:-0)","(grid:calc(.4))","not (grid:2)","not (min-grid:0)",
          "(scan)","not (scan)","(scan:interlace)","(scan:progressive)","not (scan:interlace)","not (scan:progressive)",
          "not (scan:none)","not (scan=progressive)"];
        const match=q=>matchMedia(q).matches;
        const type=match("print")?"print":"screen";
        const capability=["none","slow","fast"].find(v=>match("(update:"+v+")"))||"unknown";
        const block=["none","scroll","paged"].find(v=>match("(overflow-block:"+v+")"))||"unknown";
        const inlineAxis=["none","scroll"].find(v=>match("(overflow-inline:"+v+")"))||"unknown";
        const grid=match("(grid:0)")?"0":match("(grid:1)")?"1":"unknown";
        const scan=["interlace","progressive"].find(v=>match("(scan:"+v+")"))||
          (match("not (scan)")&&match("not (scan:interlace)")&&match("not (scan:progressive)")?"not-applicable":"unknown");
        return {type,capability,block,inlineAxis,grid,scan,w:innerWidth,h:innerHeight,dpr:devicePixelRatio,
          font:parseFloat(getComputedStyle(document.documentElement).fontSize),
          width:getComputedStyle(updateTarget).width,height:getComputedStyle(updateTarget).height,
          before:getComputedStyle(updateTarget,"::before").content,
          overflowWidth:getComputedStyle(overflowTarget).width,overflowHeight:getComputedStyle(overflowTarget).height,
          overflowBefore:getComputedStyle(overflowTarget,"::before").content,
          displayWidth:getComputedStyle(displayTarget).width,displayHeight:getComputedStyle(displayTarget).height,
          displayBefore:getComputedStyle(displayTarget,"::before").content,
          results:queries.map(q=>[q,match(q)])};
      };
      window.readAccessibility=()=>{
        const queries=["(prefers-contrast)","(prefers-contrast:no-preference)","(prefers-contrast:more)",
          "(prefers-contrast:less)","(prefers-contrast:custom)","not (prefers-contrast)",
          "(prefers-reduced-transparency)","(prefers-reduced-transparency:no-preference)",
          "(prefers-reduced-transparency:reduce)","not (prefers-reduced-transparency)",
          "(prefers-contrast:more) and (prefers-reduced-transparency:reduce)",
          "(prefers-contrast:less) or (prefers-reduced-transparency)",
          "not (prefers-contrast:high)","not (min-prefers-contrast:more)",
          "not (prefers-contrast = more)","not (prefers-reduced-transparency:more)",
          "not (prefers-reduced-transparency = reduce)",
          "(forced-colors)","(forced-colors:none)","(forced-colors:active)","not (forced-colors)",
          "(forced-colors:active) and (prefers-contrast)",
          "(forced-colors:none) and (prefers-contrast:more)",
          "not (min-forced-colors:active)","not (forced-colors = active)","not (forced-colors:invalid)"];
        const match=q=>matchMedia(q).matches;
        const pseudo=(e,name)=>{const s=getComputedStyle(e,name);return [s.forcedColorAdjust,s.color,s.backgroundColor]};
        return {w:innerWidth,h:innerHeight,dpr:devicePixelRatio,font:parseFloat(getComputedStyle(document.documentElement).fontSize),
          dark:match("(prefers-color-scheme:dark)"),reduce:match("(prefers-reduced-motion:reduce)"),
          primary:["none","coarse","fine"].find(v=>match("(pointer:"+v+")"))||"unknown",hover:match("(hover:hover)"),
          anyCoarse:match("(any-pointer:coarse)"),anyFine:match("(any-pointer:fine)"),anyHover:match("(any-hover:hover)"),
          contrast:["no-preference","more","less","custom"].find(v=>match("(prefers-contrast:"+v+")"))||"unknown",
          transparency:match("(prefers-reduced-transparency:reduce)")?"1":match("(prefers-reduced-transparency:no-preference)")?"0":"unknown",
          forcedColors:match("(forced-colors:active)")?"active":"none",
          forcedWidth:getComputedStyle(forced).width,optoutWidth:getComputedStyle(optout).width,
          forcedColor:getComputedStyle(forced).color,forcedBg:getComputedStyle(forced).backgroundColor,
          optoutColor:getComputedStyle(optout).color,optoutBg:getComputedStyle(optout).backgroundColor,
          paletteColor:getComputedStyle(palette).color,paletteBg:getComputedStyle(palette).backgroundColor,
          preserveColor:getComputedStyle(preserve).color,preserveBg:getComputedStyle(preserve).backgroundColor,
          inheritedColor:getComputedStyle(inherited).color,inheritedBg:getComputedStyle(inherited).backgroundColor,
          resetColor:getComputedStyle(reset).color,resetBg:getComputedStyle(reset).backgroundColor,
          adjustments:[preserve,inherited,reset].map(e=>getComputedStyle(e).forcedColorAdjust),
          pseudoOpt:pseudo(forced,"::before"),pseudoPreserve:pseudo(forced,"::after"),pseudoReset:pseudo(optout,"::before"),
          marker:pseudo(marker,"::marker"),hint:pseudo(hint,"::placeholder"),resetHint:pseudo(resetHint,"::placeholder"),
          grayReference:pseudo(grayReference,"::placeholder"),backdrop:pseudo(dialog,"::backdrop"),
          semanticButton:pseudo(semanticButton,null),semanticDisabled:pseudo(semanticDisabled,null),
          semanticField:pseudo(semanticField,null),semanticSystem:pseudo(semanticSystem,null),
          buttonReference:pseudo(buttonReference,null),fieldReference:pseudo(fieldReference,null),
          linkReference:pseudo(linkReference,null),disabledReference:pseudo(disabledReference,null),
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
  timeout=setTimeout(()=>{rejectAll(Error("Chromium accessibility test timed out: "+errors));child.kill();},30000);
  const {targetId}=await call("Target.createTarget",{url:pathToFileURL(page).href});
  const {sessionId}=await call("Target.attachToTarget",{targetId,flatten:true});
  let ready=false;
  for(let i=0;i<100&&!ready;++i){
    try {
      const result=await call("Runtime.evaluate",{expression:"typeof window.readAccessibility==='function'",returnByValue:true},sessionId);
      ready=result.result?.value===true;
    } catch(error) {
      if(!String(error).includes("Execution context was destroyed"))throw error;
    }
    if(!ready)await new Promise(r=>setTimeout(r,20));
  }
  assert.ok(ready,"DOM test did not mount");
  async function snapshot(){
    const result=await call("Runtime.evaluate",{expression:
      "(async()=>{await new Promise(r=>requestAnimationFrame(()=>requestAnimationFrame(r)));return window.readAccessibility()})()",
      returnByValue:true,awaitPromise:true},sessionId);
    assert.ok(!result.exceptionDetails,JSON.stringify(result.exceptionDetails));
    return result.result.value;
  }
  function verify(s,checkOrdinary=true){
    const f=v=>v?"1":"0";
    const native=spawnSync(probe,[String(s.w),String(s.h),String(s.dpr),s.dark?"dark":"light",
      s.reduce?"reduce":"no-preference",String(s.font),s.primary,f(s.hover),f(s.anyCoarse),f(s.anyFine),f(s.anyHover),s.contrast,s.transparency,s.forcedColors],
      {input:s.results.map(([q])=>q).join("\n")+"\n",encoding:"utf8"});
    assert.equal(native.status,0,native.stderr);
    assert.deepEqual(native.stdout.trim().split("\n"),s.results.map(([,match])=>f(match)));
    const active=s.forcedColors==="active";
    assert.equal(s.forcedWidth,active?"37px":"23px");
    assert.equal(s.optoutWidth,s.forcedWidth);
    assert.equal(s.optoutColor,"rgb(200, 20, 30)");assert.equal(s.optoutBg,"rgb(10, 200, 30)");
    assert.equal(s.forcedColor,active?s.paletteColor:s.optoutColor);
    assert.equal(s.forcedBg,active?s.paletteBg:s.optoutBg);
    assert.deepEqual(s.adjustments,["preserve-parent-color","none","auto"]);
    assert.equal(s.preserveColor,s.forcedColor);assert.equal(s.preserveBg,"rgb(21, 43, 65)");
    assert.equal(s.inheritedColor,s.optoutColor);assert.equal(s.inheritedBg,"rgb(21, 43, 65)");
    assert.equal(s.resetColor,active?s.paletteColor:s.optoutColor);
    assert.equal(s.resetBg,active?s.paletteBg:"rgb(21, 43, 65)");
    assert.deepEqual(s.pseudoOpt,["none",s.optoutColor,"rgb(1, 2, 3)"]);
    assert.deepEqual(s.pseudoPreserve,["preserve-parent-color",s.forcedColor,"rgb(1, 2, 3)"]);
    assert.equal(s.pseudoReset[0],"auto");assert.equal(s.pseudoReset[1],s.forcedColor);
    // Chromium ignores direct forced-color-adjust on ::marker and inherits the host.
    assert.equal(s.marker[0],"auto");assert.equal(s.marker[1],active?s.paletteColor:"rgb(20, 40, 60)");
    assert.equal(s.hint[0],"none");assert.equal(s.hint[1],s.optoutColor);
    assert.equal(s.resetHint[0],"auto");assert.equal(s.resetHint[1],active?s.grayReference[1]:s.optoutColor);
    assert.deepEqual(s.backdrop,["none",s.optoutColor,s.optoutColor]);
    if(active) {
      // Compare semantic roles rather than assuming a particular OS palette.
      assert.deepEqual(s.semanticButton.slice(1),s.buttonReference.slice(1));
      assert.deepEqual(s.semanticField.slice(1),s.fieldReference.slice(1));
      assert.deepEqual(s.semanticSystem.slice(1),s.linkReference.slice(1));
      assert.equal(s.semanticDisabled[1],s.disabledReference[1]);
      // Chromium may dim a disabled control's background with alpha.
      assert.equal(s.semanticDisabled[2].replace(/^rgba\(([^,]+, [^,]+, [^,]+), [^)]+\)$/,"rgb($1)"),s.buttonReference[2]);
    }
    if(!checkOrdinary)return;
    const more=s.contrast==="more";
    assert.equal(s.width,more?"27px":s.contrast==="less"?"39px":s.contrast==="custom"?"45px":s.contrast==="no-preference"?"15px":"13px");
    assert.equal(s.color,more?"rgb(255, 0, 0)":"rgb(0, 0, 255)");
    assert.equal(s.before,more?'""':"none");
    assert.equal(s.rich,s.transparency==="1"?"23px":"17px");
    assert.equal(s.head,more?"11px":"5px");
    assert.equal(s.scope,s.transparency==="1"?"9px":s.transparency==="0"?"3px":"0px");
    assert.equal(s.inside,s.transparency==="1"?"rgb(255, 0, 0)":s.transparency==="0"?"rgb(0, 0, 255)":"rgb(0, 0, 0)");
    assert.equal(s.outside,"rgb(0, 0, 0)");
  }
  const initial=await snapshot();verify(initial);
  for(const [contrast,transparency] of [["more","reduce"],["less","no-preference"],["custom","reduce"],["no-preference","no-preference"]]){
    await call("Emulation.setEmulatedMedia",{features:[{name:"prefers-contrast",value:contrast},
      {name:"prefers-reduced-transparency",value:transparency}]},sessionId);
    const changed=await snapshot();verify(changed);
    assert.equal(changed.contrast,contrast);
    assert.equal(changed.transparency,transparency==="reduce"?"1":"0");
    assert.deepEqual([changed.w,changed.h],[initial.w,initial.h],"Preferences must not resize the viewport");
  }
  // DevTools emulates features independently; set a coherent forced-color
  // profile explicitly rather than treating an emulated flag as OS evidence.
  await call("Emulation.setEmulatedMedia",{features:[{name:"forced-colors",value:"active"},
    {name:"prefers-contrast",value:"custom"}]},sessionId);
  const forced=await snapshot();verify(forced,false);
  assert.equal(forced.forcedColors,"active");assert.notEqual(forced.contrast,"no-preference");
  assert.deepEqual([forced.w,forced.h],[initial.w,initial.h]);
  await call("Emulation.setEmulatedMedia",{features:[{name:"forced-colors",value:"none"}]},sessionId);
  const unforced=await snapshot();verify(unforced,false);assert.equal(unforced.forcedColors,"none");
  await call("Emulation.setEmulatedMedia",{features:[]},sessionId);
  const restored=await snapshot();verify(restored);
  assert.deepEqual(restored,initial,"Original media and cascade state must be restored");
  console.log("Chromium actual emulated accessibility preference changes: all four contrast and both transparency states, forced colors and direct pseudo opt-outs; fixed viewport, native media reference and live cascade passed");
  async function updateSnapshot(){
    const result=await call("Runtime.evaluate",{expression:
      "(async()=>{await new Promise(r=>requestAnimationFrame(()=>requestAnimationFrame(r)));return window.readUpdate()})()",
      returnByValue:true,awaitPromise:true},sessionId);
    assert.ok(!result.exceptionDetails,JSON.stringify(result.exceptionDetails));
    return result.result.value;
  }
  function verifyUpdate(s,type,capability){
    assert.equal(s.type,type);assert.equal(s.capability,capability);
    const native=spawnSync(probe,[String(s.w),String(s.h),String(s.dpr),"light","no-preference",
      String(s.font),"unknown","unknown","unknown","unknown","unknown","unknown","unknown","none",
      ...Array(3+5+5).fill("unknown"),"unknown",s.capability,s.type,s.block,s.inlineAxis,
      ...Array(6).fill("unknown"),s.grid,s.scan],
      {input:s.results.map(([q])=>q).join("\n")+"\n",encoding:"utf8"});
    assert.equal(native.status,0,native.stderr);
    assert.deepEqual(native.stdout.trim().split("\n"),s.results.map(([,match])=>match?"1":"0"));
    assert.equal(s.width,capability==="fast"?"39px":capability==="slow"?"27px":"13px");
    assert.equal(s.height,capability==="none"?"91px":"17px");
    assert.equal(s.before,capability==="fast"?'""':"none");
    assert.equal(s.overflowWidth,s.block==="scroll"?"27px":s.block==="paged"?"39px":"13px");
    assert.equal(s.overflowHeight,s.inlineAxis==="scroll"?"91px":s.inlineAxis==="none"?"29px":"17px");
    assert.equal(s.overflowBefore,s.block==="scroll"?'""':"none");
    assert.equal(s.displayWidth,s.grid==="0"?"21px":s.grid==="1"?"39px":"13px");
    assert.equal(s.displayHeight,s.scan==="progressive"?"19px":s.scan==="interlace"?"29px":s.scan==="not-applicable"?"43px":"17px");
    assert.equal(s.displayBefore,s.grid==="1"?'""':"none");
  }
  const screen=await updateSnapshot();verifyUpdate(screen,"screen","fast");
  assert.equal(screen.block,"scroll");assert.equal(screen.inlineAxis,"scroll");
  // Author overflow rules must not change the UA affordances.
  for(const mode of ["hidden","scroll"]){
    await call("Runtime.evaluate",{expression:`document.documentElement.style.overflow="${mode}"`},sessionId);
    const changed=await updateSnapshot();
    assert.deepEqual([changed.block,changed.inlineAxis],[screen.block,screen.inlineAxis]);
    verifyUpdate(changed,"screen","fast");
  }
  await call("Runtime.evaluate",{expression:'document.documentElement.style.removeProperty("overflow")'},sessionId);
  // Browser's actual print media behavior, not an injected update value.
  await call("Emulation.setEmulatedMedia",{media:"print",features:[]},sessionId);
  const print=await updateSnapshot();verifyUpdate(print,"print","none");
  assert.equal(print.block,"paged");assert.equal(print.inlineAxis,"none");
  assert.deepEqual([print.w,print.h],[screen.w,screen.h]);
  await call("Emulation.setEmulatedMedia",{media:"screen",features:[]},sessionId);
  const resumed=await updateSnapshot();verifyUpdate(resumed,"screen","fast");
  assert.deepEqual(resumed,screen);
  console.log("Chromium screen/print update and overflow media, author overflow independence and live packaged registration/generated cascade passed");
  console.log("Chromium actual screen/print grid/scan:",screen.grid+"/"+screen.scan,print.grid+"/"+print.scan,"native reference and packaged CSS passed");

  // Emulate a hardware divider, not a synthetic media feature value.
  // The browser independently computes viewport segment counts and styles.
  async function segmentSnapshot(){
    const result=await call("Runtime.evaluate",{expression:
      "(async()=>{await new Promise(r=>requestAnimationFrame(()=>requestAnimationFrame(r)));return window.readSegments()})()",
      returnByValue:true,awaitPromise:true},sessionId);
    assert.ok(!result.exceptionDetails,JSON.stringify(result.exceptionDetails));
    return result.result.value;
  }
  function verifySegments(s){
    const [x,y]=s.counts;
    const native=spawnSync(probe,[String(s.w),String(s.h),String(s.dpr),"light","no-preference",String(s.font),
      "unknown","unknown","unknown","unknown","unknown","unknown","unknown","none",
      ...Array(3+5+5).fill("unknown"),"unknown","unknown","screen",
      ...Array(6).fill("unknown"),String(x),String(y)],
      {input:s.results.map(([q])=>q).join("\n")+"\n",encoding:"utf8"});
    assert.equal(native.status,0,native.stderr);
    assert.deepEqual(native.stdout.trim().split("\n"),s.results.map(([,match])=>match?"1":"0"));
    assert.equal(s.width,x===1?"21px":x>=2?"39px":"13px");
    assert.equal(s.height,y===1?"19px":y>=2?"29px":"17px");
    assert.equal(s.before,x>=2?'""':"none");
  }
  const segmentBaseline=await segmentSnapshot();verifySegments(segmentBaseline);
  let geometrySupported=true;
  try {
    await call("Emulation.setDisplayFeaturesOverride",{features:[{orientation:"vertical",offset:Math.floor(segmentBaseline.w/2),maskLength:20}]},sessionId);
  } catch(error) {
    if(!String(error).includes("-32601"))throw error;
    geometrySupported=false;console.log("Chromium display-feature geometry override unavailable; baseline only");
  }
  if(geometrySupported){
    const splitX=await segmentSnapshot();verifySegments(splitX);
    assert.deepEqual(splitX.counts,[2,1]);
    assert.deepEqual([splitX.w,splitX.h],[segmentBaseline.w,segmentBaseline.h]);
    await call("Emulation.setDisplayFeaturesOverride",{features:[{orientation:"horizontal",offset:Math.floor(segmentBaseline.h/2),maskLength:20}]},sessionId);
    const splitY=await segmentSnapshot();verifySegments(splitY);
    assert.deepEqual(splitY.counts,[1,2]);
    assert.deepEqual([splitY.w,splitY.h],[segmentBaseline.w,segmentBaseline.h]);
    await call("Emulation.clearDisplayFeaturesOverride",{},sessionId);
    const clear=await segmentSnapshot();verifySegments(clear);assert.deepEqual(clear,segmentBaseline);
    console.log("Chromium actual emulated hinge geometry changes segment media, fixed viewport, packaged CSS and native reference passed");
  }

  // Separate static document: disabling script execution must not require a
  // page-side script to observe CSS. CDP reads the actual computed style.
  const scriptingPage=join(workspace,"scripting.html");
  writeFileSync(scriptingPage,`<!doctype html><meta charset="utf-8">
    <style>
      @property --script-width{syntax:"<length>";inherits:false;initial-value:13px}
      #scripting-target{width:var(--script-width);height:17px}
      @media (scripting:none){@property --script-width{syntax:"<length>";inherits:false;initial-value:21px}}
      @media (scripting:initial-only){@property --script-width{syntax:"<length>";inherits:false;initial-value:27px}}
      @media (scripting:enabled){@property --script-width{syntax:"<length>";inherits:false;initial-value:39px}}
      @media (scripting){#scripting-target{height:29px}}
      @media not (scripting){#scripting-target{height:19px}}
    </style>
    <div id="scripting-target" data-ran="no"></div>
    <script>document.getElementById("scripting-target").setAttribute("data-ran","yes")</script>`);
  await call("DOM.enable",{},sessionId);
  await call("CSS.enable",{},sessionId);
  async function scriptSnapshot(disabled){
    await call("Emulation.setScriptExecutionDisabled",{value:disabled},sessionId);
    const url=pathToFileURL(scriptingPage).href+(disabled?"?disabled":"?enabled");
    await call("Page.navigate",{url},sessionId);
    for(let i=0;i<100;++i){
      try {
        const {root}=await call("DOM.getDocument",{},sessionId);
        if(root.documentURL===url){
          const {nodeId}=await call("DOM.querySelector",{nodeId:root.nodeId,selector:"#scripting-target"},sessionId);
          if(nodeId){
            const {attributes}=await call("DOM.getAttributes",{nodeId},sessionId);
            const ran=attributes[attributes.indexOf("data-ran")+1];
            if(ran===(disabled?"no":"yes")){
              const {computedStyle}=await call("CSS.getComputedStyleForNode",{nodeId},sessionId);
              const css=Object.fromEntries(computedStyle.map(({name,value})=>[name,value]));
              return {width:css.width,height:css.height,ran};
            }
          }
        }
      } catch(error) {
        if(!String(error).includes("Could not find node with given id"))throw error;
      }
      await new Promise(r=>setTimeout(r,20));
    }
    throw Error("Scripting media test document not ready");
  }
  const enabled=await scriptSnapshot(false);
  assert.deepEqual(enabled,{width:"39px",height:"29px",ran:"yes"});
  const disabled=await scriptSnapshot(true);
  assert.deepEqual(disabled,{width:"21px",height:"19px",ran:"no"});
  const reenabled=await scriptSnapshot(false);
  assert.deepEqual(reenabled,enabled);
  for(const observed of [enabled,disabled,reenabled]){
    const scripting={"21px":"none","27px":"initial-only","39px":"enabled"}[observed.width];
    const native=spawnSync(probe,["800","600","1","light","no-preference","16",
      "unknown","unknown","unknown","unknown","unknown","unknown","unknown","none",
      ...Array(3+5+5).fill("unknown"),"unknown","unknown","screen",
      "unknown","unknown","unknown","unknown","unknown",scripting],
      {input:"(scripting:none)\n(scripting:initial-only)\n(scripting:enabled)\n(scripting)\nnot (scripting)\n",encoding:"utf8"});
    assert.equal(native.status,0,native.stderr);
    assert.deepEqual(native.stdout.trim().split("\n"),[
      observed.width==="21px",observed.width==="27px",observed.width==="39px",
      observed.height==="29px",observed.height==="19px"].map(v=>v?"1":"0"));
  }
  console.log("Chromium actual document scripting enabled/disabled/re-enabled, static CSS and conditional registration passed");

} finally {
  clearTimeout(timeout);
  if(child?.pid&&child.exitCode===null&&child.signalCode===null){
    const ended=once(child,"exit").catch(()=>{});
    child.kill();await ended;
  }
  rmSync(workspace,{recursive:true,force:true});
}
