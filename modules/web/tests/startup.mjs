// Test the bootstrap state machine independently of a browser installation.
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { runInNewContext } from "node:vm";

const source=readFileSync(new URL("../dom.js",import.meta.url),"utf8");
const bootstrap=source.slice(source.indexOf("function updateStartupSplash("),source.indexOf("async function mountLadybyte("));
function fixture({reduced=false,reject=false}={}) {
  const view={hidden:false},poster={hidden:false},message={textContent:"Loading…",setAttribute(k,v){this[k]=v;}};
  const progress={hidden:false,removeAttribute(k){delete this[k];}};
  const video={hidden:true,muted:false,dataset:{src:"startup/intro.webm"},
    pauses:0,plays:0,load(){},pause(){++this.pauses;},removeAttribute(k){delete this[k];},
    play(){++this.plays;return reject?Promise.reject(Error("unsupported")):Promise.resolve();}};
  const media={matches:reduced,change:null,
    addEventListener(_,f){this.change=f;},removeEventListener(){this.change=null;}};
  const map={"lb-startup":view,"lb-startup-poster":poster,"lb-startup-video":video,
    "lb-startup-progress":progress,"lb-startup-message":message};
  const api=runInNewContext(bootstrap+"\n({startSplash,updateStartupSplash})",{
    document:{getElementById:id=>map[id]},window:{matchMedia:()=>media}
  });
  return {api,view,poster,message,progress,video,media};
}
const f=fixture();
const show=f.api.startSplash();
await Promise.resolve();
assert.equal(f.video.muted,true);
assert.equal(f.video.src,"startup/intro.webm");
assert.equal(f.poster.hidden,true);
f.api.updateStartupSplash(0,"Preparing");
assert.equal(f.progress.value,0);
assert.equal(f.message.textContent,"Preparing");
f.api.updateStartupSplash(.75,"Assets");
assert.equal(f.progress.value,.75);
f.api.updateStartupSplash(-1);
assert.equal("value" in f.progress,false);
show.finish();
assert.equal(f.view.hidden,true);
assert.equal(f.video.hidden,true);
assert.equal("src" in f.video,false);
assert.equal(f.media.change,null);
const reduce=fixture({reduced:true});
reduce.api.startSplash();
assert.equal(reduce.video.plays,0);
assert.equal(reduce.poster.hidden,false);
const fail=fixture({reject:true});
const controller=fail.api.startSplash();
await Promise.resolve();await Promise.resolve();
assert.equal(fail.poster.hidden,false);
controller.fail("Unable to load Wasm");
assert.equal(fail.progress.hidden,true);
assert.equal(fail.message.role,"alert");
assert.equal(fail.message.textContent,"Unable to load Wasm");
console.log("Startup progress, real zero, unknown, reduced motion, playback fallback and failure passed");
