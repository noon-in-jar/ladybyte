// Exercise actual CSSOM substitution through the browser adapter, without WASM.
import {spawnSync} from "node:child_process";
import {mkdtempSync, readFileSync, writeFileSync, rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {pathToFileURL} from "node:url";
import assert from "node:assert/strict";

const browser = process.argv[2] || "chromium";
const workspace = mkdtempSync(join(tmpdir(), "ladybyte-custom-properties-"));
try {
  const script = readFileSync(new URL("../dom.js", import.meta.url), "utf8")
    .replace(/window\.ladybyte = mountLadybyte\([^\n]*\);/, "");
  const html = `<!doctype html><meta charset=utf-8><body>
<div id="app"></div><p id="status"></p><output id="result">FAILED</output>
<script>${script}</script>
<script>
  const expect = (ok, message) => {if (!ok) { document.getElementById("result").textContent = message; throw Error(message); }};
  const root = document.querySelector("#app");
  const css = {
    "app://style.css": "#panel {--accent:red; --alias:var(--accent); color:blue; --size:4px;} button{color:var(--alias); padding:var(--size); border:var(--size) solid var(--accent);} .hot{--accent:green; --size:8px !important;} #save{--size:20px;} .invalid{color:var(--bad,red); --bad:3px;} .scoped{--scope:13px;}",
    "app://scope.css": ":scope{--scoped:13px;}"
  };
  const adapter = bridge(root, document.querySelector("#status"), {global:["app://style.css"],css,scoped:css});
  adapter.apply(0,"start","",0);
  adapter.apply(1,"create","",0); adapter.apply(1,"id","panel",0); adapter.apply(1,"place","0",0);
  adapter.apply(2,"create","",3); adapter.apply(2,"id","save",0); adapter.apply(2,"classes","hot",0); adapter.apply(2,"place","1",0);
  adapter.apply(3,"create","",2); adapter.apply(3,"place","2",0);
  const panel=root.firstElementChild, button=panel.firstElementChild, child=button.firstElementChild;
  const style = el=>getComputedStyle(el);
  adapter.apply(2,"css","--size:30px; margin:var(--unknown,var(--size));",0);
  expect(style(button).color==="rgb(255, 0, 0)","inherited alias recomputed");
  expect(style(button).borderTopColor==="rgb(0, 128, 0)" && style(button).borderTopWidth==="8px","priority and border");
  expect(style(button).paddingTop==="8px" && style(button).marginTop==="8px","nested fallback");
  adapter.apply(3,"css","color:var(--accent); font-size:var(--size)",0);
  expect(style(child).color==="rgb(0, 128, 0)" && style(child).fontSize==="8px","child inheritance");
  adapter.apply(2,"classes","hot invalid",0);
  expect(style(button).color==="rgb(0, 0, 255)","invalid winner must inherit, not use earlier red");
  adapter.apply(2,"css","--size:12px !important; --a:var(--b); --b:var(--a); --my_value:9px; margin:var(--my_value); margin-bottom:var(--a,18px);",0);
  expect(style(button).marginBottom==="18px" && style(button).paddingTop==="12px" && style(button).marginTop==="9px","cycle and inline priority");
  adapter.apply(2,"boundary","",1); adapter.apply(2,"scope","app://scope.css",0); adapter.apply(2,"finishScope","",0);
  adapter.apply(3,"boundary","",1); adapter.apply(3,"css","font-size:var(--scoped)",0);
  expect(style(child).fontSize==="13px","inheritance across scope boundary");
  adapter.apply(2,"css","--empty: ; color:var(--empty,red);",0);
  expect(style(button).color==="rgb(0, 0, 255)","empty custom property must not use fallback");
  adapter.apply(2,"css","",0);
  expect(style(button).paddingTop==="8px","inline replacement");
  let rejected=false; try {adapter.apply(2,"css","--a:url(https://example.com/asset.png)",0);} catch (_) {rejected=true;}
  expect(rejected,"asset policy bypass");
  document.getElementById("result").textContent="CUSTOM_PROPERTIES_PASSED";
</script></body></html>`;
  const path = join(workspace, "test.html");
  writeFileSync(path, html);
  const result = spawnSync(browser, ["--headless=new","--disable-gpu","--no-first-run",
    "--disable-background-networking","--user-data-dir="+join(workspace,"profile"),
    "--dump-dom",pathToFileURL(path).href], {encoding:"utf8",timeout:30000,maxBuffer:2**20});
  assert.equal(result.status,0,result.stderr);
  assert.match(result.stdout,/<output id="result">CUSTOM_PROPERTIES_PASSED<\/output>/);
  console.log("Browser custom properties, fallback, priority, scopes and invalid values passed");
} finally {
  rmSync(workspace,{recursive:true,force:true});
}
