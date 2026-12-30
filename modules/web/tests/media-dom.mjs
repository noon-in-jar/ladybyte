// Exercise packaged responsive CSS through the actual Ladybyte Web DOM
// adapter in real portrait and landscape browser viewports.
import {spawnSync} from "node:child_process";
import {mkdtempSync,mkdirSync,readFileSync,writeFileSync,rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {fileURLToPath,pathToFileURL} from "node:url";
import assert from "node:assert/strict";

const browser=process.argv[2]||"chromium";
const workspace=mkdtempSync(join(tmpdir(),"ladybyte-media-dom-"));
try {
  const resources=join(workspace,"resources"),config=join(workspace,"resources.toml"),site=join(workspace,"site");
  mkdirSync(resources);writeFileSync(config,'[resources]\nroot="resources"\n[[package]]\nname="app"\n');
  writeFileSync(join(resources,"main.css"),`
    @media (width >= 700px) {
      @layer high,low;
      @property --media-size {syntax:"<length>";inherits:false;initial-value:80px}
      #media {border-radius:8px;}
      #media-rich Span {font-size:23px;color:red;}
      Panel#media::before {content:"";width:12px;height:7px;background-color:green;display:block;}
    }
    @layer low{#media{color:red}} @layer high{#media{color:blue}}
    @media (width < 700px) {
      @property --media-size {syntax:"<length>";inherits:false;initial-value:30px}
      #media {border-radius:3px;}
      #media-rich Span {font-size:17px;color:blue;}
    }
    #media {width:var(--media-size);height:40px}
    @property --dpi {syntax:"<length>";inherits:false;initial-value:11px}
    @media (min-resolution:2dppx) {
      @property --dpi {syntax:"<length>";inherits:false;initial-value:22px}
      #preferences {padding:8px}
    }
    @media (prefers-color-scheme:light){#preferences{color:green}}
    @media (prefers-color-scheme:dark){#preferences{color:red}}
    #preferences {width:var(--dpi);height:30px;color-scheme:dark}
    @property --motion-size {syntax:"<length>";inherits:false;initial-value:13px}
    #motion {width:var(--motion-size);height:40px}
    @media (prefers-reduced-motion:reduce) {
      @layer motion-high,motion-low;
      @property --motion-size {syntax:"<length>";inherits:false;initial-value:39px}
      #motion {padding:8px}
      #motion-rich Span {font-size:23px;color:red}
      Panel#motion::before {content:"";width:12px;height:7px;background-color:green;display:block}
    }
    @layer motion-low{#motion{color:red}} @layer motion-high{#motion{color:blue}}
    @media (prefers-reduced-motion:no-preference) {
      @property --motion-size {syntax:"<length>";inherits:false;initial-value:27px}
      #motion-rich Span {font-size:17px;color:blue}
    }
    @media not (prefers-reduced-motion) {#motion{padding:3px}}
    @property --input-size {syntax:"<length>";inherits:false;initial-value:13px}
    #input-media {width:var(--input-size);height:40px}
    @media (pointer:coarse) {@property --input-size {syntax:"<length>";inherits:false;initial-value:27px}}
    @media (pointer:fine) {@property --input-size {syntax:"<length>";inherits:false;initial-value:39px}}
    @media (any-pointer:coarse) and (any-pointer:fine) {
      @layer input-high,input-low;
      Panel#input-media::before {content:"";width:12px;height:7px;background-color:green;display:block}
    }
    @layer input-low{#input-media{color:red}} @layer input-high{#input-media{color:blue}}
    @media (hover:hover) {#input-rich Span {font-size:23px;color:red}}
    @media (hover:none) {#input-rich Span {font-size:17px;color:blue}}
    @media (any-hover) {#input-media{padding:8px}}
    @media not (any-hover) {#input-media{padding:3px}}

  `);
  const packed=spawnSync("python3",["-c",
    "import sys;sys.path.insert(0,sys.argv[1]);import bundle;from pathlib import Path;bundle.package(Path(sys.argv[2]),Path(sys.argv[3]),Path(sys.argv[4]),'app://main.css')",
    fileURLToPath(new URL("../",import.meta.url)),config,resources,site],{encoding:"utf8"});
  assert.equal(packed.status,0,packed.stderr);
  const data=JSON.parse(readFileSync(join(site,"resources.json"),"utf8"));
  const script=readFileSync(join(site,"dom.js"),"utf8").replace(/window\.ladybyte = mountLadybyte\([^\n]*\);/,"");
  const page=join(workspace,"test.html");
  writeFileSync(page,`<!doctype html><meta charset=utf-8><body>
    <div id="app"></div><p id="status"></p><output id="result">FAILED</output>
    <script>${script}</script>
    <script>
      const expect=(ok,message)=>{if(!ok){document.getElementById("result").textContent=message;throw Error(message)}};
      const root=document.querySelector("#app");
      const adapter=bridge(root,document.querySelector("#status"),${JSON.stringify(data)});
      adapter.apply(0,"start","",0);
      function node(id,type,name,parent){
        adapter.apply(id,"create","",type);adapter.apply(id,"id",name,0);adapter.apply(id,"place",String(parent),0);
        return document.getElementById(name);
      }
      const media=node(1,0,"media",0),paragraph=node(2,39,"media-rich",0),span=node(3,18,"span",2);
      const preferences=node(4,0,"preferences",0);
      const motion=node(9,0,"motion",0),motionRich=node(10,39,"motion-rich",0),motionSpan=node(11,18,"motion-span",10);
      const reduced=matchMedia("(prefers-reduced-motion:reduce)").matches;
      expect(reduced===(new URLSearchParams(location.search).get("reduce")==="true"),"expected browser reduced-motion profile");
      const motionStyle=getComputedStyle(motion),motionBefore=getComputedStyle(motion,"::before");
      expect(motionStyle.width===(reduced?"39px":"27px"),"reduced-motion registered width");
      expect(motionStyle.paddingTop===(reduced?"8px":"3px"),"reduced-motion padding");
      expect(motionStyle.color===(reduced?"rgb(255, 0, 0)":"rgb(0, 0, 255)"),"reduced-motion layer order");
      expect(getComputedStyle(motionSpan).fontSize===(reduced?"23px":"17px"),"reduced-motion rich style");
      expect(motionBefore.content===(reduced?'""':"none"),"reduced-motion generated box");
      const inputMedia=node(12,0,"input-media",0),inputRich=node(13,39,"input-rich",0),inputSpan=node(14,18,"input-span",13);
      const coarse=matchMedia("(pointer:coarse)").matches,fine=matchMedia("(pointer:fine)").matches;
      const hover=matchMedia("(hover:hover)").matches,anyHover=matchMedia("(any-hover:hover)").matches;
      const mixed=matchMedia("(any-pointer:coarse) and (any-pointer:fine)").matches;
      const inputStyle=getComputedStyle(inputMedia),inputBefore=getComputedStyle(inputMedia,"::before");
      expect(inputStyle.width===(coarse?"27px":fine?"39px":"13px"),"primary pointer registered width");
      expect(inputStyle.paddingTop===(anyHover?"8px":"3px"),"any-hover padding");
      expect(inputStyle.color===(mixed?"rgb(255, 0, 0)":"rgb(0, 0, 255)"),"mixed pointer layer order");
      expect(getComputedStyle(inputSpan).fontSize===(hover?"23px":"17px"),"primary hover rich style");
      expect(inputBefore.content===(mixed?'""':"none"),"mixed pointer generated box");

      const wide=innerWidth>=700,style=getComputedStyle(media),rich=getComputedStyle(span),before=getComputedStyle(media,"::before");
      expect(style.width===(wide?"80px":"30px"),"registered width: "+style.width);
      expect(style.color===(wide?"rgb(255, 0, 0)":"rgb(0, 0, 255)"),"conditional layer order: "+style.color);
      expect(style.borderTopLeftRadius===(wide?"8px":"3px"),"conditional ordinary value");
      expect(rich.fontSize===(wide?"23px":"17px"),"conditional rich selector: "+rich.fontSize);
      expect(before.content===(wide?'""':"none"),"conditional generated content: "+before.content);
      if(wide)expect(before.width==="12px"&&before.height==="7px","conditional generated box");
      const density=matchMedia("(min-resolution:2dppx)").matches;
      const dark=matchMedia("(prefers-color-scheme:dark)").matches;
      const stylePrefs=getComputedStyle(preferences);
      expect(stylePrefs.width===(density?"22px":"11px"),"actual density registration");
      expect(stylePrefs.color===(dark?"rgb(255, 0, 0)":"rgb(0, 128, 0)"),"host preference independent of forced color-scheme");
      const headChild=node(5,0,"head-child",0);
      const scope=node(6,0,"scope-root",0),inside=node(7,2,"inside",6),outside=node(8,2,"outside",0);
      const headCss='Label{color:black}'+
        '@media (width >= 700px){@property --head-media{syntax:"<length>";inherits:false;initial-value:28px}}'+
        '@media (width < 700px){@property --head-media{syntax:"<length>";inherits:false;initial-value:14px}}'+
        '@media (prefers-reduced-motion:reduce){@property --head-motion{syntax:"<length>";inherits:false;initial-value:11px}}'+
        '@media (pointer:coarse){@property --head-input{syntax:"<length>";inherits:false;initial-value:10px}}'+
        '@media (pointer:fine){@property --head-input{syntax:"<length>";inherits:false;initial-value:5px}}'+
        '#head-child{width:var(--head-media);height:30px;margin:var(--head-motion,2px);padding:var(--head-input,2px)}';
      adapter.apply(0,"headBegin","",0);adapter.apply(0,"headStyle",headCss,0);adapter.apply(0,"headCommit","",0);
      const scopedCss='@media (width >= 700px){:scope{padding:9px;& > Label{color:red}}}'+
        '@media (width < 700px){:scope{padding:3px;& > Label{color:blue}}}'+
        '@media (prefers-reduced-motion:reduce){:scope{margin:7px}}'+
        '@media (any-hover:hover){:scope{border:2px solid green}}';
      adapter.apply(6,"boundary","",1);adapter.apply(6,"scopeInline",scopedCss,0);adapter.apply(6,"finishScope","",0);
      expect(getComputedStyle(headChild).width===(wide?"28px":"14px"),"runtime media registration");
      expect(getComputedStyle(headChild).marginTop===(reduced?"11px":"2px"),"runtime reduced-motion registration");
      expect(getComputedStyle(scope).marginTop===(reduced?"7px":"0px"),"scoped reduced-motion condition");
      expect(getComputedStyle(headChild).paddingTop===(coarse?"10px":fine?"5px":"2px"),"runtime pointer registration");
      expect(getComputedStyle(scope).borderTopWidth===(anyHover?"2px":"0px"),"runtime scoped any-hover");
      expect(getComputedStyle(scope).paddingTop===(wide?"9px":"3px"),"scoped runtime media root");
      expect(getComputedStyle(inside).color===(wide?"rgb(255, 0, 0)":"rgb(0, 0, 255)"),"scoped media nested selector");
      expect(getComputedStyle(outside).color==="rgb(0, 0, 0)","scoped media leaked outside boundary");
      for(const unsafe of ['@media (width>0px){@import "bad.css";}', '@media (width>0px){Label{background:u/**/rl(x)}}',
        '@media-x (width>0px){Label{color:red}}']){
        adapter.apply(0,"headBegin","",0);adapter.apply(0,"headStyle",unsafe,0);
        let rejected=false;try{adapter.apply(0,"headCommit","",0)}catch(_){rejected=true}
        expect(rejected,"unsafe runtime media accepted");
        expect(getComputedStyle(headChild).width===(wide?"28px":"14px"),"invalid Head erased active media registration");
      }
      adapter.apply(6,"boundary","",1);
      adapter.apply(6,"scopeInline",'@media (width>0px){@property --x{syntax:"*";inherits:false}}',0);
      let rejected=false;try{adapter.apply(6,"finishScope","",0)}catch(_){rejected=true}
      expect(rejected,"scoped runtime media registered a document property");
      document.getElementById("result").textContent="MEDIA_DOM_PASSED";
    </script></body></html>`);
  for(const [size,extra] of [["800,600",[]],["600,800",[]],["800,600",["--force-device-scale-factor=2"]],["800,600",["--force-prefers-reduced-motion"]],["600,800",["--touch-events=enabled"]]]){
    const rendered=spawnSync(browser,["--headless=new","--disable-gpu",
      "--no-first-run","--disable-background-networking","--window-size="+size,
      ...extra,"--user-data-dir="+join(workspace,"profile"),"--dump-dom",pathToFileURL(page).href+"?reduce="+extra.includes("--force-prefers-reduced-motion")],
      {encoding:"utf8",timeout:30000,maxBuffer:2**20});
    assert.equal(rendered.status,0,rendered.stderr);
    assert.match(rendered.stdout,/<output id="result">MEDIA_DOM_PASSED<\/output>/);
  }
  console.log("Packaged and safe runtime media DOM styles passed in landscape, portrait, 2x density, reduced motion and observed pointer/hover profiles; host scheme independent of forced color-scheme");
} finally {rmSync(workspace,{recursive:true,force:true});}
