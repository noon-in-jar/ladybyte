// Run with a temporary fake-indexeddb install, no runtime dependency.
// node web_probe.mjs /path/to/probe.js /path/to/fake-indexeddb/build/esm/index.js
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { runInThisContext } from "node:vm";
import { pathToFileURL } from "node:url";
const {indexedDB}=await import(pathToFileURL(process.argv[3]));
const createStorage=runInThisContext(readFileSync(new URL("../../web/storage.js",import.meta.url),"utf8")+
  "\ncreateLadybyteStorage");
const factory=(await import(pathToFileURL(process.argv[2]))).default;
async function probe(mode) {
  let complete;
  const done=new Promise(resolve=>complete=resolve);
  const module=await factory({storage:createStorage(()=>indexedDB),onProbe:complete});
  module._lb_storage_probe(mode);
  let timer;
  try {
    assert.equal(await Promise.race([done,new Promise((_,reject)=>{
      timer=setTimeout(()=>reject(new Error("Wasm storage probe timed out")),10000);
    })]),0,"Wasm SQLite persistence probe");
  } finally {clearTimeout(timer);}
}
await probe(0);
await probe(1);
const api=createStorage(()=>indexedDB);
const latest=await api.read("org.ladybyte.webprobe:learner");
assert.equal(latest.revision,2);
assert(latest.bytes.byteLength>0);
assert.deepEqual(await api.read("org.ladybyte.webprobe:other"),{revision:0,bytes:new Uint8Array()});
await assert.rejects(api.write("org.ladybyte.webprobe:learner",1,new Uint8Array([0])),{storageCode:2});
const race=await Promise.allSettled([
  api.write("org.ladybyte.webprobe:race",0,new Uint8Array([1])),
  api.write("org.ladybyte.webprobe:race",0,new Uint8Array([2]))
]);
assert.equal(race.filter(result=>result.status==="fulfilled").length,1);
assert.equal(race.find(result=>result.status==="rejected").reason.storageCode,2);
assert.equal((await api.read("org.ladybyte.webprobe:race")).revision,1);
await assert.rejects(createStorage(()=>undefined).read("test"),{storageCode:1});
console.log("Wasm SQLite, IndexedDB snapshot roundtrip, isolated keys, stale-write rejection and unavailable storage passed");
