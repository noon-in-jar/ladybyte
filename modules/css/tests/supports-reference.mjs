// Compare condition grammar against actual Chromium @supports blocks.
// The C++ probe has fixture capabilities, not the native rendered widget API.
// Usage: node supports-reference.mjs <chromium> <ladybyte-css-supports-reference>
import {spawnSync} from "node:child_process";
import {mkdtempSync,writeFileSync,rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {pathToFileURL} from "node:url";
import assert from "node:assert/strict";

const [browser,probe]=process.argv.slice(2);
assert.ok(browser&&probe,"Expected Chromium and the native test probe");
const queries=[
  "(color:red)","(COLOR:red)","(color: RED!important)","(color:red;)",
  "(color:red;color:blue)","(color:)","(--x:)","(--x: !important)",
  "(--x:{a:b})","(--x:a ! b)","(--x:a;b)","(color:var(--missing))",
  "(color:var())","(color:url(foo))","(nonsense:yes)","not (nonsense:yes)",
  "not (color:red;)","not ()","not (123)","not (and)","not (not)",
  "not (not (color:red) garbage)","not ((color:red) garbage)",
  "not ((color:red) and (color:red) or (color:red))",
  "(color:red)and(color:red)","(color:red)and (color:red)",
  "(color:red) and(color:red)","(color:red)/**/and/**/(color:red)",
  "not(color:red)","not not(color:red)","not (color:red) or (color:red)",
  "(color:red) or (color:red) and (color:red)",
  "(color:red) or ((color:blue) and (color:red))",
  "(display:flex) and (display:grid)","selector(.foo)","selector(.foo,.bar)",
  "selector(:is(.foo,.bar))","selector(:is(.foo,:nonsense))",
  "selector(:nonsense)","not selector(:nonsense)","selector(div > span)",
  "selector (div)","not selector (div)","unknown(foo)","not unknown(foo)",
  "not (unknown(foo))","not (foo { bar })","not (foo [bar])","not (foo [bar))",
  "not (x: ;)","not (x: !)","not (color:red !important !important)",
  "not (color:[)])","not (color:#invalid)","color:red",
  "(color:red), (color:blue)","(c\\6flor:red)","(color:red) AND (color:blue)",
  "not (color:red) and (color:red)","not (color:red) and unknown(foo)"
];
const dir=mkdtempSync(join(tmpdir(),"ladybyte-supports-"));
try {
  const page=join(dir,"test.html");
  writeFileSync(page,`<!doctype html><meta charset=utf-8><pre id="result"></pre><div id="probe"></div><script>
    const target=document.getElementById("probe"),s=document.createElement("style");
    document.head.append(s);
    const results=${JSON.stringify(queries)}.map(q=>{
      s.textContent='#probe {color:blue} @supports '+q+' {#probe {color:red}}';
      return getComputedStyle(target).color==='rgb(255, 0, 0)';
    });
    document.getElementById("result").textContent=JSON.stringify(results);
  </script>`);
  const rendered=spawnSync(browser,["--headless=new","--disable-gpu",
    "--no-first-run","--disable-background-networking",
    "--user-data-dir="+join(dir,"profile"),"--dump-dom",pathToFileURL(page).href],
    {encoding:"utf8",timeout:30000,maxBuffer:2**20});
  assert.equal(rendered.status,0,rendered.stderr);
  const match=rendered.stdout.match(/<pre id="result">([^<]+)<\/pre>/);
  assert.ok(match,rendered.stdout);
  const result=JSON.parse(match[1]);
  const native=spawnSync(probe,[],{input:queries.join("\n")+"\n",encoding:"utf8",timeout:30000});
  assert.equal(native.status,0,native.stderr);
  const answers=native.stdout.trim().split("\n");
  assert.equal(answers.length,queries.length);
  for(let i=0;i<queries.length;++i)assert.equal(answers[i],result[i]?"1":"0",queries[i]);
  console.log(`${queries.length} actual Chromium @supports grammar cases matched fixture capabilities`);
} finally {rmSync(dir,{recursive:true,force:true});}
