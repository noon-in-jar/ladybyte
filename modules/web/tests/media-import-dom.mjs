// Confirm a media-conditioned package import contributes its layer and
// registered defaults only when the actual browser viewport matches.
import {spawnSync} from "node:child_process";
import {mkdtempSync,mkdirSync,readFileSync,writeFileSync,rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {fileURLToPath,pathToFileURL} from "node:url";
import assert from "node:assert/strict";
const browser=process.argv[2]||"chromium";
const workspace=mkdtempSync(join(tmpdir(),"ladybyte-media-import-"));
try {
  const resources=join(workspace,"resources"),config=join(workspace,"resources.toml"),site=join(workspace,"site");
  mkdirSync(join(resources,"parts"),{recursive:true});
  writeFileSync(config,'[resources]\nroot="resources"\n[[package]]\nname="app"\n');
  writeFileSync(join(resources,"main.css"),`
    @import "parts/responsive.css" layer(high) (width >= 700px);
    @layer low {Panel#target{color:red}}
    @layer high {Panel#target{color:blue}}
    Panel#target{width:var(--import-size,15px);height:30px}
  `);
  writeFileSync(join(resources,"parts","responsive.css"),`
    Panel#target{padding:9px}
    @property --import-size {syntax:"<length>";inherits:false;initial-value:21px}
  `);
  const packed=spawnSync("python3",["-c",
    "import sys;sys.path.insert(0,sys.argv[1]);import bundle;from pathlib import Path;bundle.package(Path(sys.argv[2]),Path(sys.argv[3]),Path(sys.argv[4]),'app://main.css')",
    fileURLToPath(new URL("../",import.meta.url)),config,resources,site],{encoding:"utf8"});
  assert.equal(packed.status,0,packed.stderr);
  const data=JSON.parse(readFileSync(join(site,"resources.json"),"utf8"));
  assert.ok(!Object.hasOwn(data.scoped,"app://main.css"),"Conditional global registration cannot leak into component scope");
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
      adapter.apply(1,"create","",0);adapter.apply(1,"id","target",0);adapter.apply(1,"place","0",0);
      const style=getComputedStyle(document.getElementById("target")),wide=innerWidth>=700;
      expect(style.color===(wide?"rgb(255, 0, 0)":"rgb(0, 0, 255)"),"conditional import layer precedence: "+style.color);
      expect(style.paddingTop===(wide?"9px":"0px"),"conditional import declaration");
      expect(style.width===(wide?"21px":"15px"),"conditional registered default: "+style.width);
      document.getElementById("result").textContent="MEDIA_IMPORT_PASSED";
    </script></body></html>`);
  for(const size of ["800,600","600,800"]){
    const rendered=spawnSync(browser,["--headless=new","--disable-gpu",
      "--no-first-run","--disable-background-networking","--window-size="+size,
      "--user-data-dir="+join(workspace,"profile"),"--dump-dom",pathToFileURL(page).href],
      {encoding:"utf8",timeout:30000,maxBuffer:2**20});
    assert.equal(rendered.status,0,rendered.stderr);
    assert.match(rendered.stdout,/<output id="result">MEDIA_IMPORT_PASSED<\/output>/);
  }
  console.log("Packaged conditional import, active layer order and registered default passed");
} finally {rmSync(workspace,{recursive:true,force:true});}
