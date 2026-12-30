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
        '#head-child{width:var(--head-media);height:30px}';
      adapter.apply(0,"headBegin","",0);adapter.apply(0,"headStyle",headCss,0);adapter.apply(0,"headCommit","",0);
      const scopedCss='@media (width >= 700px){:scope{padding:9px;& > Label{color:red}}}'+
        '@media (width < 700px){:scope{padding:3px;& > Label{color:blue}}}';
      adapter.apply(6,"boundary","",1);adapter.apply(6,"scopeInline",scopedCss,0);adapter.apply(6,"finishScope","",0);
      expect(getComputedStyle(headChild).width===(wide?"28px":"14px"),"runtime media registration");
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
  for(const [size,extra] of [["800,600",[]],["600,800",[]],["800,600",["--force-device-scale-factor=2"]]]){
    const rendered=spawnSync(browser,["--headless=new","--disable-gpu",
      "--no-first-run","--disable-background-networking","--window-size="+size,
      ...extra,"--user-data-dir="+join(workspace,"profile"),"--dump-dom",pathToFileURL(page).href],
      {encoding:"utf8",timeout:30000,maxBuffer:2**20});
    assert.equal(rendered.status,0,rendered.stderr);
    assert.match(rendered.stdout,/<output id="result">MEDIA_DOM_PASSED<\/output>/);
  }
  console.log("Packaged and safe runtime media DOM styles passed in landscape, portrait and 2x density; host scheme independent of forced color-scheme");
} finally {rmSync(workspace,{recursive:true,force:true});}
