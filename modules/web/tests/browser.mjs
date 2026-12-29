// Node 22+, no browser automation packages. Run against a local build only.
import {spawn} from "node:child_process";
import {createServer} from "node:http";
import {readFile, mkdtemp, rm} from "node:fs/promises";
import {join} from "node:path";
import {tmpdir} from "node:os";
import {once} from "node:events";
import {setTimeout as delay} from "node:timers/promises";
import assert from "node:assert/strict";

const [browser, site] = process.argv.slice(2);
const types = {html:"text/html", js:"text/javascript", wasm:"application/wasm", json:"application/json",
               png:"image/png", woff2:"font/woff2", ttf:"font/ttf"};
const requests = [];
const server = createServer(async (req, res) => {
  if (req.url === "/favicon.ico") return res.writeHead(204).end();
  const name = req.url === "/" ? "index.html" : req.url.slice(1);
  try {
    if (!/^(assets\/)?[a-zA-Z0-9_-]+\.[a-z0-9]+$/.test(name)) throw Error();
    const data = await readFile(join(site, name));
    requests.push(name);
    res.writeHead(200, {"Content-Type":types[name.split(".").pop()] || "application/octet-stream"});
    res.end(data);
  } catch (e) { console.log(name,e.message); res.writeHead(404).end(); }
});
server.listen(0, "127.0.0.1");
await once(server, "listening");
const profile = await mkdtemp(join(tmpdir(), "ladybyte-web-"));
const child = spawn(browser, ["--headless=new", "--disable-gpu", "--no-first-run",
  "--disable-background-networking", "--no-default-browser-check", "--remote-debugging-port=0",
  "--user-data-dir=" + profile, "about:blank"], {windowsHide:true, stdio:"ignore"});
let socket;
try {
  let port;
  for (let i=0; i<100 && !port; ++i) {
    await delay(100);
    port = await readFile(join(profile, "DevToolsActivePort"), "utf8").then(s => s.split("\n")[0].trim(), () => "");
  }
  assert(port, "Browser did not start");
  const targets = await (await fetch("http://127.0.0.1:" + port + "/json/list")).json();
  socket = new WebSocket(targets.find(t => t.type === "page").webSocketDebuggerUrl);
  await once(socket, "open");
  let serial = 0;
  function call(method, params = {}) {
    const id = ++serial;
    return new Promise((resolve,reject) => {
      const timeout = setTimeout(() => {
        cleanup();
        reject(Error(method + " timed out"));
      }, 15000);
      function cleanup() {
        clearTimeout(timeout);
        socket.removeEventListener("message", receive);
        socket.removeEventListener("close", closed);
      }
      function closed() {
        cleanup();
        if (method === "Browser.close") resolve();
        else reject(Error(method + " disconnected"));
      }
      function receive(e) {
        const msg = JSON.parse(e.data);
        if (msg.id !== id) return;
        cleanup();
        if (msg.error) reject(Error(msg.error.message));
        else resolve(msg.result);
      }
      socket.addEventListener("message", receive);
      socket.addEventListener("close", closed);
      socket.send(JSON.stringify({id,method,params}));
    });
  }
  async function evaluate(expression) {
    const {result,exceptionDetails} = await call("Runtime.evaluate",
      {expression, awaitPromise:true, returnByValue:true});
    if (exceptionDetails) throw Error(exceptionDetails.exception?.description || exceptionDetails.text);
    return result.value;
  }
  const resize = width => call("Emulation.setDeviceMetricsOverride",
    {width,height:800,deviceScaleFactor:1,mobile:false});
  socket.addEventListener("message", e => {
    const msg = JSON.parse(e.data);
    if(msg.method === "Runtime.exceptionThrown") console.error(msg.params.exceptionDetails.exception?.description);
    if(msg.method === "Log.entryAdded") console.log(msg.params.entry.text);
  });
  await call("Runtime.enable");
  await call("Log.enable");
  await resize(960);
  await call("Page.navigate", {url:"http://127.0.0.1:" + server.address().port});
  for (let i=0; i<100; ++i) {
    await delay(100);
    if (await evaluate("!!window.ladybyte")) break;
  }
  console.log(requests, await evaluate("navigator.userAgent"), await evaluate("document.body.innerText"));
  await evaluate("window.ladybyte.then(m => { window.mod=m; })");
  assert(requests.includes("app.wasm"));
  if (!process.argv.includes("text") && !process.argv.includes("range") && !process.argv.includes("basic") && !process.argv.includes("image") && !process.argv.includes("toggle") && !process.argv.includes("selection"))
    assert.equal(await evaluate("document.querySelector('#count')?.textContent"), "0");
  if (process.argv.includes("selection")) {
    await exerciseSelection();
  } else if (process.argv.includes("toggle")) {
    await exerciseToggle();
  } else if (process.argv.includes("image")) {
    await exerciseImage();
  } else if (process.argv.includes("basic")) {
    await exerciseBasic();
  } else if (process.argv.includes("range")) {
    await exerciseRange();
  } else if (process.argv.includes("text")) {
    await exerciseText();
  } else if (process.argv.includes("imperative")) {
    await exerciseImperative();
  } else if (process.argv.includes("starter")) {
    assert.equal(await evaluate("getComputedStyle(document.querySelector('.workspace')).padding"), "24px");
    await evaluate("document.querySelector('#increment').click()");
    assert.equal(await evaluate("document.querySelector('#count').textContent"), "1");
    assert.equal(await evaluate("document.title.endsWith('Feature Lab')"), true);
    for (let i=0;i<2;i++) {
      await evaluate("document.querySelector('#lab-next').click()");
      await evaluate("Promise.resolve()");
      if(i===0)assert.equal(await evaluate("(()=>{const e=document.querySelector('#lab-marker-first');return e.tagName==='LI'&&getComputedStyle(e,'::marker').color==='rgb(17, 102, 85)'&&getComputedStyle(e).color==='rgb(18, 52, 86)'})()"),true);
    }
    assert.equal(await evaluate("document.querySelector('#lab-page').textContent"), "Text input");
    assert.equal(await evaluate("getComputedStyle(document.querySelector('#lab-notes'),'::placeholder').color"),"rgb(18, 52, 86)");
    assert.equal(await evaluate("(()=>{const e=document.querySelector('#lab-link-demo');window.originalRichLink=e.querySelector('a');return e.querySelectorAll('a').length===2&&getComputedStyle(e,'::before').color==='rgb(17, 102, 85)'})()"),true);
    await evaluate("document.querySelector('#lab-link-demo a').click()");
    assert.equal(await evaluate("document.body.innerText.includes('Activated link: /learn')"),true);
    await evaluate("document.querySelector('#lab-rich-decoration-toggle').click()");
    assert.equal(await evaluate("window.originalRichLink===document.querySelector('#lab-link-demo a')"),true);
    assert.equal(await evaluate("getComputedStyle(document.querySelector('#lab-link-demo'),'::before').content.includes('Review:')"),true);
    await evaluate("document.querySelectorAll('#lab-link-demo a')[1].click()");
    assert.equal(await evaluate("document.body.innerText.includes('Activated link: #review')"),true);
    await evaluate("document.querySelector('#lab-next').click()");
    await evaluate("Promise.resolve()");
    assert.equal(await evaluate("document.querySelector('#lab-page').textContent"), "Toggles");
    assert.equal(await evaluate("(()=>{const e=document.querySelector('#lab-default-check');return e.hasAttribute('data-lb-default')&&e.getAttribute('aria-checked')==='false'&&getComputedStyle(e).borderTopLeftRadius==='17px'})()"),true);
    await evaluate("document.querySelector('#lab-default-check').click()");
    assert.equal(await evaluate("getComputedStyle(document.querySelector('#lab-default-check')).borderTopLeftRadius"),"23px");
    await evaluate("document.querySelector('#lab-default-toggle').click()");
    assert.equal(await evaluate("(()=>{const e=document.querySelector('#lab-default-check');return !e.hasAttribute('data-lb-default')&&e.getAttribute('aria-checked')==='true'})()"),true);
    await evaluate("document.querySelector('#lab-radio-right').click()");
    assert.equal(await evaluate("(()=>{const e=document.querySelector('#lab-radio-left');return e.hasAttribute('data-lb-default')&&e.getAttribute('aria-checked')==='false'&&getComputedStyle(e).paddingLeft==='11px'})()"),true);
    await evaluate("document.querySelector('#lab-next').click()");
    await evaluate("Promise.resolve()");
    assert.equal(await evaluate("document.querySelector('#lab-page').textContent"), "Ranges");
    await evaluate("document.querySelector('#lab-full').click()");
    assert.equal(await evaluate("document.querySelector('#lab-progress').value"), 100);
    await evaluate("document.querySelector('#lab-unknown').click()");
    assert.equal(await evaluate("(()=>{const e=document.querySelector('#lab-progress');return e.position===-1&&!e.hasAttribute('value')&&getComputedStyle(e).borderTopLeftRadius==='19px'})()"),true);
    await evaluate("document.querySelector('#lab-zero').click()");
    assert.equal(await evaluate("document.querySelector('#lab-progress').position"),-1);
    await evaluate("document.querySelector('#lab-unknown').click()");
    assert.equal(await evaluate("(()=>{const e=document.querySelector('#lab-progress');return e.position===0&&e.hasAttribute('value')})()"),true);
    for(let i=0;i<2;i++) {await evaluate("document.querySelector('#lab-next').click()");await evaluate("Promise.resolve()");}
    assert.equal(await evaluate("(()=>{const e=document.querySelector('#lab-generated');return e.textContent==='Authored text'&&e.childElementCount===0&&getComputedStyle(e,'::before').color==='rgb(0, 102, 0)'&&getComputedStyle(e,'::after').color==='rgb(129, 1, 0)'})()"),true);
    assert.equal(await evaluate("(()=>{const e=document.querySelector('#lab-generated-button');window.originalDecoratedButton=e;return e.tagName==='BUTTON'&&e.textContent==='Decorated action'&&getComputedStyle(e,'::before').color==='rgb(17, 102, 85)'&&getComputedStyle(e,'::after').color==='rgb(18, 52, 86)'})()"),true);
    await evaluate("document.querySelector('#lab-generated-button').click()");
    assert.equal(await evaluate("(()=>{const e=document.querySelector('#lab-generated-button');return originalDecoratedButton===e&&e.textContent==='Decorated action'&&getComputedStyle(e,'::before').content.includes('Review:')})()"),true);
    await evaluate("document.querySelector('#lab-generated-button').click()");
    assert.equal(await evaluate("getComputedStyle(document.querySelector('#css-editor'),'::placeholder').color"),"rgb(17, 102, 85)");
    assert.equal(await evaluate("(()=>{const e=document.querySelector('#lab-important'),s=getComputedStyle(e);return s.color==='rgb(17, 102, 85)'&&s.paddingLeft==='8px'&&getComputedStyle(e,'::before').color==='rgb(18, 52, 86)'})()"),true);
    const generatedChildOffset="(()=>{const panel=document.querySelector('#lab-generated-panel'),child=document.querySelector('#lab-generated-child');return child.getBoundingClientRect().top-panel.getBoundingClientRect().top})()";
    const emptyBoxOffset=await evaluate(generatedChildOffset);
    assert(emptyBoxOffset>=16);
    assert.equal(await evaluate("(()=>{const panel=document.querySelector('#lab-generated-panel'),child=document.querySelector('#lab-generated-child');return panel.childElementCount===1&&getComputedStyle(panel,'::before').paddingTop==='6px'&&getComputedStyle(child).borderTopLeftRadius==='17px'})()"),true);
    const sizedGenerated="(()=>{const s=getComputedStyle(document.querySelector('#lab-sized-generated'),'::before');return [s.boxSizing,s.width,s.height,s.paddingTop,s.borderTopLeftRadius]})()";
    assert.deepEqual(await evaluate(sizedGenerated),["border-box","60px","20px","6px","5px"]);
    await evaluate("document.querySelector('#selector-demo').click()");
    assert.equal(await evaluate("getComputedStyle(document.querySelector('#lab-generated'),'::after').color"),"rgb(0, 102, 0)");
    assert.equal(await evaluate("getComputedStyle(document.querySelector('#css-editor'),'::placeholder').color===getComputedStyle(document.querySelector('#css-editor')).color"),true);
    assert((await evaluate(generatedChildOffset))>emptyBoxOffset);
    assert.equal(await evaluate("document.querySelector('#lab-generated-panel').childElementCount"),1);
    const autoSize=await evaluate(sizedGenerated);
    assert.notEqual(autoSize[1],"60px");assert.deepEqual(autoSize.slice(2),["12px","6px","5px"]);
    await evaluate("document.querySelector('#css-dialog-trigger').click()");
    await evaluate("Promise.resolve()");
    assert.equal(await evaluate("(()=>{const e=document.querySelector('#css-dialog'),sample=document.createElement('div');sample.style.backgroundColor='#12345680';return e.matches(':modal')&&getComputedStyle(e,'::backdrop').backgroundColor===sample.style.backgroundColor})()"),true);
    await evaluate("document.querySelector('#css-dialog-close').click()");
    await evaluate("Promise.resolve()");
    assert.equal(await evaluate("document.querySelector('#css-dialog').matches(':modal')"),false);
    await evaluate("document.querySelector('#lab-home').click()");
    assert.equal(await evaluate("document.querySelector('#count').textContent"), "1");
    // Open the common storage page, use actual IndexedDB, then reload the
    // browser document and retrieve the value from a fresh Wasm instance.
    const openStorage="Array.from(document.querySelectorAll('button')).find(b=>b.textContent==='User storage').click()";
    const persistentText="مرحبا 世界 — saved across reload";
    const waitFor=async expression=>{
      for(let i=0;i<100;++i){
        try {if(await evaluate(expression))return;}catch(_) {}
        await delay(100);
      }
      throw Error("Storage UI did not reach expected state: "+expression);
    };
    await evaluate(openStorage);
    await evaluate(`(()=>{const e=document.querySelector('#lab-storage-value');e.value=${JSON.stringify(persistentText)};e.dispatchEvent(new Event('input',{bubbles:true}));document.querySelector('#lab-storage-save').click()})()`);
    await waitFor("document.querySelector('#lab-storage-status')?.textContent==='Saved to persistent user storage'");
    await call("Page.reload");
    await waitFor("!!document.querySelector('#count')");
    await evaluate("window.ladybyte.then(m=>{window.mod=m})");
    await evaluate(openStorage);
    await evaluate("document.querySelector('#lab-storage-load').click()");
    await waitFor("document.querySelector('#lab-storage-status')?.textContent==='Loaded saved message'");
    assert.equal(await evaluate("document.querySelector('#lab-storage-value').value"),persistentText);
  } else {
    await exerciseExample();
  }
  async function exerciseSelection() {
    assert.equal(await evaluate("selection_combo.tagName==='SELECT' && selection_combo.selectedIndex===1 && selection_other.selectedIndex===-1"),true);
    assert.equal(await evaluate("selection_combo.options[1].textContent"),"音楽 🎵");
    assert.equal(await evaluate("selection_combo.options[2].textContent"),"<img src=x>");
    assert.equal(await evaluate("selection_combo.querySelectorAll('img').length"),0);
    await evaluate("window.originalCombo=selection_combo; window.originalOption=selection_combo.options[0]; window.beforeBelow=JSON.stringify(selection_below.getBoundingClientRect()); selection_combo.focus()");
    // Open the real browser picker with trusted mouse input, then dismiss it.
    const rect = await evaluate("({x:selection_combo.getBoundingClientRect().x+10,y:selection_combo.getBoundingClientRect().y+10})");
    for (const type of ["mousePressed","mouseReleased"])
      await call("Input.dispatchMouseEvent",{type,...rect,button:"left",clickCount:1});
    if (await evaluate("CSS.supports('selector(:open)')"))
      assert.equal(await evaluate("selection_combo.matches(':open')"),true);
    assert.equal(await evaluate("JSON.stringify(selection_below.getBoundingClientRect())===beforeBelow"),true);
    for(const type of ["keyDown","keyUp"])
      await call("Input.dispatchKeyEvent",{type,key:"Escape",code:"Escape",windowsVirtualKeyCode:27});
    assert.equal(await evaluate("selection_combo.selectedIndex===1 && selection_changes.textContent==='0'"),true);
    await evaluate("window.dispatchFromDom=mod._lb_event; mod._lb_event=(id,type,v)=>{if(type===6)window.selectId=id;dispatchFromDom(id,type,v)};selection_combo.selectedIndex=2;selection_combo.dispatchEvent(new Event('change'))");
    assert.equal(await evaluate("selection_changes.textContent"),"1");
    await evaluate("selection_combo.dispatchEvent(new Event('change')); mod._selection_set(0); mod._selection_widen()");
    assert.equal(await evaluate("selection_combo.selectedIndex===0 && selection_changes.textContent==='1' && originalCombo===selection_combo && originalOption===selection_combo.options[0]"),true);
    await evaluate("mod._selection_enable(0); dispatchFromDom(selectId,6,2)");
    assert.equal(await evaluate("selection_combo.disabled && selection_changes.textContent==='1'"),true);
    await evaluate("mod._selection_enable(1); mod._selection_set(1); mod._selection_reduce(1)");
    assert.equal(await evaluate("selection_combo.options.length===1 && selection_combo.selectedIndex===-1 && selection_changes.textContent==='1'"),true);
    await evaluate("selection_other.selectedIndex=0;selection_other.dispatchEvent(new Event('change'))");
    assert.equal(await evaluate("selection_other.selectedIndex"),0);
    await evaluate("mod._selection_imperative()");
    assert.equal(await evaluate("imperative_combo.selectedIndex===1 && imperative_select.selectedIndex===-1"),true);
    assert.equal(await evaluate("mod._selection_validate()"),3);
    await evaluate("mod._selection_imperative_reduce()");
    assert.equal(await evaluate("imperative_combo.options.length===1 && imperative_combo.selectedIndex===-1 && mod._selection_imperative_index()===-1 && mod._selection_imperative_changes()===0"),true);
    await evaluate("imperative_combo.selectedIndex=0;imperative_combo.dispatchEvent(new Event('change'));imperative_combo.dispatchEvent(new Event('change'))");
    assert.equal(await evaluate("mod._selection_imperative_changes()===1 && mod._selection_imperative_index()===0"),true);
    await evaluate("mod._lb_clear()");
    assert.equal(await evaluate("document.getElementById('app').children.length===0 && !document.querySelector('[role=alert]')"),true);
  }
  async function exerciseToggle() {
    assert.equal(await evaluate("toggle_check.role==='checkbox' && toggle_check.textContent==='Remember' && toggle_power.role==='switch' && toggle_radio1.role==='radio'"),true);
    const checked = id => evaluate(id+".getAttribute('aria-checked')==='true'");
    assert.equal(await checked("toggle_check"),false);
    assert.equal(await checked("toggle_power"),true);
    assert.equal(await checked("toggle_radio1"),true);
    assert.equal(await checked("toggle_radio2"),false);
    assert.equal(await checked("other_radio"),true);
    await evaluate("toggle_check.focus()");
    for (const type of ["keyDown","keyUp"])
      await call("Input.dispatchKeyEvent",{type,key:" ",code:"Space",windowsVirtualKeyCode:32});
    assert.equal(await checked("toggle_check"),true);
    assert.equal(await evaluate("toggle_changes.textContent"),"1");
    await call("Input.dispatchKeyEvent",{type:"keyDown",key:"Enter",code:"Enter",windowsVirtualKeyCode:13,text:"\r"});
    await call("Input.dispatchKeyEvent",{type:"keyDown",key:"Enter",code:"Enter",windowsVirtualKeyCode:13,text:"\r",autoRepeat:true});
    await call("Input.dispatchKeyEvent",{type:"keyUp",key:"Enter",code:"Enter",windowsVirtualKeyCode:13});
    assert.equal(await checked("toggle_check"),false);
    assert.equal(await evaluate("toggle_changes.textContent"),"2");
    await evaluate("mod._toggle_set(1); mod._toggle_set(0); mod._toggle_enable(0); toggle_check.click()");
    assert.equal(await checked("toggle_check"),false);
    assert.equal(await evaluate("toggle_check.disabled && toggle_changes.textContent==='2'"),true);
    await evaluate("mod._toggle_enable(1); toggle_power.click()");
    assert.equal(await checked("toggle_power"),false);
    assert.equal(await evaluate("toggle_changes.textContent"),"3");
    await evaluate(`
      window.r1=toggle_radio1;window.r2=toggle_radio2;
      window.dispatchFromDom=mod._lb_event;
      mod._lb_event=(id,type,v)=>{if(type===0)window.radioId=id;dispatchFromDom(id,type,v)};
      toggle_radio2.click();toggle_radio2.click();toggle_radio2.focus();
    `);
    assert.equal(await checked("toggle_radio1"),false);
    assert.equal(await checked("toggle_radio2"),true);
    assert.equal(await checked("other_radio"),true);
    assert.equal(await evaluate("radio_changes.textContent"),"1");
    await evaluate("mod._toggle_reverse(1)");
    assert.equal(await evaluate("r2===toggle_radio2 && r1===toggle_radio1 && document.activeElement===r2 && toggle_group.firstElementChild===r2"),true);
    await evaluate("mod._toggle_select(1); toggle_radio1.click()");
    assert.equal(await checked("toggle_radio1"),true);
    assert.equal(await checked("toggle_radio2"),false);
    assert.equal(await evaluate("radio_changes.textContent"),"1");
    await evaluate("window.staleRadio=radioId; mod._toggle_include(0); mod._toggle_include(1); dispatchFromDom(staleRadio,0,0)");
    assert.equal(await evaluate("!r1.isConnected && r1.onclick===null && toggle_radio1!==r1 && radio_changes.textContent==='1'"),true);
    assert.equal(await checked("toggle_radio1"),true);
    await evaluate("mod._toggle_imperative()");
    assert.equal(await checked("imperative_radio1"),false);
    assert.equal(await checked("imperative_radio2"),true);
    assert.equal(await checked("imperative_other"),true);
    await evaluate("mod._toggle_move()");
    assert.equal(await checked("imperative_radio2"),true);
    await evaluate("mod._toggle_regroup()");
    assert.equal(await checked("imperative_radio1"),true);
    assert.equal(await checked("imperative_radio2"),false);
    assert.equal(await evaluate("mod._toggle_imperative_changes()"),0);
    await evaluate("imperative_radio2.click()");
    assert.equal(await checked("imperative_radio1"),false);
    assert.equal(await checked("imperative_radio2"),true);
    assert.equal(await checked("imperative_other"),true);
    assert.equal(await evaluate("mod._toggle_imperative_changes()"),1);
    await evaluate("mod._lb_clear()");
    assert.equal(await evaluate("document.getElementById('app').children.length===0 && !document.querySelector('[role=alert]')"),true);
  }
  async function exerciseImage() {
    assert.equal(await evaluate("artwork.tagName==='IMG' && artwork.alt==='Cover' && getComputedStyle(artwork).objectFit==='contain'"), true);
    assert.equal(await evaluate("artwork.decode().then(()=>artwork.naturalWidth)"), 1);
    await evaluate("window.initialArtwork=artwork; window.initialSrc=artwork.getAttribute('src'); mod._image_style()");
    assert.equal(await evaluate("initialArtwork===artwork && initialSrc===artwork.getAttribute('src') && artwork.alt==='Album' && getComputedStyle(artwork).objectFit==='cover' && artwork.style.width==='80px'"), true);
    await evaluate("mod._image_uri(2)");
    assert.equal(await evaluate("initialArtwork===artwork && initialSrc!==artwork.getAttribute('src') && artwork.decode().then(()=>artwork.naturalWidth===1)"), true);
    await evaluate("mod._image_uri(0)");
    assert.equal(await evaluate("initialArtwork===artwork && !artwork.hasAttribute('src')"), true);
    await evaluate("mod._image_uri(1)");
    assert.equal(await evaluate("artwork.getAttribute('src')===initialSrc"), true);
    await evaluate("mod._image_uri(3)");
    assert.equal(await evaluate("!initialArtwork.isConnected && document.querySelector('[role=alert]').textContent.includes('Unknown image')"), true);
    await evaluate("mod._image_restart(); mod._image_imperative()");
    assert.equal(await evaluate("imperative_image.alt==='Imperative' && getComputedStyle(imperative_image).objectFit==='fill' && imperative_image.decode().then(()=>imperative_image.naturalWidth===1)"), true);
    assert.equal(await evaluate("mod._image_invalid()"), 3);
    assert.equal(await evaluate("imperative_image.getAttribute('src')===initialSrc && !document.querySelector('[role=alert]')"), true);
    await evaluate("mod._image_imperative_clear()");
    assert.equal(await evaluate("!imperative_image.hasAttribute('src')"), true);
    await evaluate("mod._image_imperative_restore()");
    assert.equal(await evaluate("getComputedStyle(imperative_image).objectFit==='none' && imperative_image.style.width==='40px' && imperative_image.decode().then(()=>imperative_image.naturalWidth===1)"), true);
    await evaluate("mod._lb_clear()");
    assert.equal(await evaluate("document.getElementById('app').children.length===0"), true);
    await evaluate("mod._image_picture(); window.retainedPicture=responsive_cover");
    const pictureCheck = async (uri, width, scale) => {
      await call("Emulation.setDeviceMetricsOverride",{width,height:800,deviceScaleFactor:scale,mobile:false});
      for(let i=0;i<60;i++) {
        if(await evaluate(`(async()=>{const image=responsive_cover.querySelector("img");
          const assets=await fetch("resources.json").then(r=>r.json());
          return image.complete && image.naturalWidth>0 && image.currentSrc.endsWith(assets.images[${JSON.stringify(uri)}]);})()`))return;
        await delay(50);
      }
      throw Error("Responsive Picture did not select "+uri);
    };
    await pictureCheck("app://images/tall.png",390,1);
    await pictureCheck("app://images/wide.png",900,1);
    await pictureCheck("app://images/retina.png",900,2);
    assert.equal(await evaluate("retainedPicture===responsive_cover && responsive_cover.tagName==='PICTURE' && responsive_cover.querySelector('img').alt==='Responsive cover'"), true);
    await evaluate("mod._image_picture_imperative()");
    assert.equal(await evaluate(`(async()=>{const img=imperative_picture.querySelector("img");
      const assets=await fetch("resources.json").then(r=>r.json());await img.decode();
      return img.currentSrc.endsWith(assets.images["app://images/wide.png"]);})()`),true);
    await evaluate("mod._lb_clear()");
    assert(requests.filter(name => name.startsWith("assets/") && name.endsWith(".png")).length >= 2);
    assert.equal(await evaluate("!document.querySelector('[role=alert]')"),true);
  }
  async function exerciseBasic() {
    assert.equal(await evaluate("basic_count.textContent"), "0");
    assert.equal(await evaluate("getComputedStyle(basic_root).flexDirection"), "column");
    assert.equal(await evaluate("getComputedStyle(basic_root).gap"), "8px");
    assert.equal(await evaluate("getComputedStyle(basic_rows).gap"), "0px");
    assert.equal(await evaluate("mod._basic_imperative_rejected()"), 1);
    await evaluate(`
      window.oldFirst = basic_row1; window.oldRows = basic_rows; window.oldLabel = basic_count;
      window.dispatchFromDom = mod._lb_event;
      mod._lb_event = (id, type, value) => {
        if (type === 0) window.basicButtonId = id;
        dispatchFromDom(id, type, value);
      };
      basic_row1.focus();
    `);
    for (const type of ["keyDown", "keyUp"])
      await call("Input.dispatchKeyEvent", {type, key:"Enter", code:"Enter", windowsVirtualKeyCode:13, text:type==="keyDown"?"\r":""});
    assert.equal(await evaluate("basic_count.textContent"), "1");
    await evaluate("mod._basic_mode(2); mod._basic_reverse(1)");
    assert.equal(await evaluate("oldFirst===basic_row1 && oldRows===basic_rows && oldLabel===basic_count && document.activeElement===oldFirst && basic_rows.lastElementChild===oldFirst"), true);
    assert.equal(await evaluate("basic_rows.className"), "reversed");
    assert.equal(await evaluate("getComputedStyle(basic_rows).gap"), "12px");
    await evaluate("basic_row1.click()");
    assert.equal(await evaluate("basic_count.textContent"), "3");
    await evaluate("mod._basic_mode(0); basic_row1.click()");
    assert.equal(await evaluate("basic_count.textContent"), "3");
    await evaluate("mod._basic_mode(1); mod._basic_enabled(0); dispatchFromDom(basicButtonId,0,0)");
    assert.equal(await evaluate("basic_rows.inert && basic_count.textContent==='3'"), true);
    await evaluate("mod._basic_enabled(1); mod._basic_visible(0); dispatchFromDom(basicButtonId,0,0)");
    assert.equal(await evaluate("basic_rows.hidden && basic_count.textContent==='3'"), true);
    await evaluate("mod._basic_visible(1); mod._basic_reverse(0); mod._basic_include(0)");
    assert.equal(await evaluate("!oldFirst.isConnected && oldFirst.onclick===null && getComputedStyle(basic_rows).gap==='0px'"), true);
    await evaluate("window.staleBasic = basicButtonId; mod._basic_include(1); dispatchFromDom(staleBasic,0,0); oldFirst.click()");
    assert.equal(await evaluate("basic_count.textContent"), "3");
    assert.equal(await evaluate("oldFirst!==basic_row1 && basic_rows.firstElementChild===basic_row1"), true);
    await evaluate("basic_row1.click()");
    assert.equal(await evaluate("basic_count.textContent"), "4");
    await evaluate("window.lastButton=basic_row1; mod._basic_imperative(); dispatchFromDom(basicButtonId,0,0); lastButton.click()");
    assert.equal(await evaluate("after_basic.textContent==='Ready' && lastButton.onclick===null"), true);
    await evaluate("mod._basic_restart(); dispatchFromDom(staleBasic,0,0)");
    assert.equal(await evaluate("basic_count.textContent"), "0");
    await evaluate("mod._lb_clear()");
    assert.equal(await evaluate("document.getElementById('app').children.length===0 && !document.querySelector('[role=alert]')"), true);
    await evaluate("mod._basic_empty_handler(); empty_action.click()");
    assert.equal(await evaluate("empty_label.textContent==='Ready' && !document.querySelector('[role=alert]')"), true);
    await evaluate("mod._basic_image(0)");
    assert.equal(await evaluate("basic_image.tagName==='IMG' && basic_image.alt==='Cover' && !basic_image.hasAttribute('src') && basic_image.style.width==='64px'"), true);
    await evaluate("mod._basic_image(1)");
    assert.equal(await evaluate("document.getElementById('app').children.length===0 && document.querySelector('[role=alert]').textContent.includes('Unknown image')"), true);
    await evaluate("mod._basic_restart()");
    assert.equal(await evaluate("basic_count.textContent==='0' && !document.querySelector('[role=alert]')"), true);
    // The UIKit host uses the same Context-bound retained lifecycle.
    await evaluate("mod._basic_context_bound(); window.boundButton=basic_row1; basic_row1.click()");
    assert.equal(await evaluate("basic_count.textContent==='1'"), true);
    await evaluate("mod._basic_context_release(); boundButton.click()");
    assert.equal(await evaluate("!boundButton.isConnected && boundButton.onclick===null && document.getElementById('app').children.length===0"), true);
    await evaluate("mod._basic_viewport(); window.viewportButton = viewport_button; viewportButton.focus()");
    assert.equal(await evaluate("viewport_width.textContent"), "960");
    assert.equal(await evaluate("viewport_orientation.textContent"), "Landscape");
    assert.equal(await evaluate("getComputedStyle(viewport_panel).flexDirection"), "row");
    await resize(390);
    for (let i=0; i<100 && await evaluate("viewport_width.textContent") !== "390"; ++i) await delay(20);
    assert.equal(await evaluate("viewport_width.textContent"), "390");
    assert.equal(await evaluate("viewport_orientation.textContent"), "Portrait");
    assert.equal(await evaluate("getComputedStyle(viewport_panel).flexDirection"), "column");
    assert.equal(await evaluate("viewport_content.textContent"), "800");
    assert.equal(await evaluate("viewportButton===viewport_button && document.activeElement===viewportButton"), true);
    // Simulate an inset-only update through the actual Wasm bridge.
    await evaluate("mod._lb_viewport(390,800,0,44,0,34,1)");
    assert.equal(await evaluate("viewport_content.textContent"), "722");
    assert.equal(await evaluate("viewportButton===viewport_button"), true);
    await resize(960);
    for (let i=0; i<100 && await evaluate("viewport_width.textContent") !== "960"; ++i) await delay(20);
    assert.equal(await evaluate("viewport_orientation.textContent"), "Landscape");
    await evaluate("mod._basic_restart(); mod._lb_clear()");
  }
  async function exerciseRange() {
    assert.equal(await evaluate("getComputedStyle(range_toolbar).flexDirection"), "row");
    assert.equal(await evaluate("getComputedStyle(range_toolbar).gap"), "6px");
    assert.equal(await evaluate("range_toolbar.getAttribute('role')"), "toolbar");
    assert.equal(await evaluate("range_level.valueAsNumber"), 35);
    assert.equal(await evaluate("range_progress.max"), 100);
    assert.equal(await evaluate("range_progress.value"), 25);
    // The reflected .value alone is insufficient: a missing value attribute
    // reads 0 yet renders indeterminate (position -1).
    for (const id of ["range_zero", "range_min"]) {
      assert.equal(await evaluate(`${id}.hasAttribute('value') && ${id}.position===0 && !${id}.matches(':indeterminate')`),true);
    }
    await evaluate("mod._range_set(10)");
    assert.equal(await evaluate("range_progress.position"),0);
    await evaluate("mod._range_set(35)");
    assert.equal(await evaluate("range_progress.position"),0.25);
    assert.equal(await evaluate("range_separator.getAttribute('aria-orientation')"),"vertical");
    assert.equal(await evaluate("range_separator.getAttribute('role')"),"separator");
    assert.equal(await evaluate("getComputedStyle(range_separator).pointerEvents"),"none");
    await evaluate("window.spinInput=range_spin.querySelector('input'); spinInput.focus()");
    assert.equal(await evaluate("spinInput.getAttribute('aria-valuenow')"),"2.5");
    await evaluate("spinInput.value='3.3'; spinInput.dispatchEvent(new Event('input'))");
    assert.equal(await evaluate("spin_edits.textContent"),"0");
    for (const type of ["keyDown","keyUp"])
      await call("Input.dispatchKeyEvent",{type,key:"Enter",code:"Enter",windowsVirtualKeyCode:13});
    assert.equal(await evaluate("Number(spin_value.textContent)"),3.3);
    assert.equal(await evaluate("spin_edits.textContent"),"1");
    for (const type of ["keyDown","keyUp"])
      await call("Input.dispatchKeyEvent",{type,key:"ArrowUp",code:"ArrowUp",windowsVirtualKeyCode:38});
    assert.equal(await evaluate("spinInput.value"),"3.8");
    assert.equal(await evaluate("spin_edits.textContent"),"2");
    await evaluate("spinInput.value='-'; spinInput.dispatchEvent(new KeyboardEvent('keydown',{key:'Enter'}))");
    assert.equal(await evaluate("spinInput.value"),"3.8");
    await evaluate("spinInput.value='4.1'; spinInput.dispatchEvent(new KeyboardEvent('keydown',{key:'Escape'}))");
    assert.equal(await evaluate("spinInput.value"),"3.8");
    await evaluate("spinInput.value='7'; spinInput.blur()");
    assert.equal(await evaluate("spinInput.value"),"3.8");
    assert.equal(await evaluate("spin_edits.textContent"),"2");
    await evaluate("mod._spin_set(100)");
    assert.equal(await evaluate("spinInput.value"),"10");
    assert.equal(await evaluate("spin_edits.textContent"),"2");
    await evaluate("range_spin.querySelector('button').click()");
    assert.equal(await evaluate("spinInput.value"),"9.5");
    assert.equal(await evaluate("spin_edits.textContent"),"3");
    await evaluate("mod._spin_enabled(0); range_spin.querySelectorAll('button')[1].click()");
    assert.equal(await evaluate("spinInput.disabled && spin_edits.textContent==='3'"),true);
    await evaluate("mod._spin_enabled(1)");
    assert.equal(await evaluate("range_spin.querySelector('input')===spinInput"),true);
    await evaluate(`
      window.originalRange=range_level; window.originalProgress=range_progress;
      window.dispatchFromDom=mod._lb_event;
      mod._lb_event=(id,type,value)=>{ if(type===1) window.rangeId=id; dispatchFromDom(id,type,value); };
      range_level.focus();
    `);
    for (const type of ["keyDown","keyUp"])
      await call("Input.dispatchKeyEvent",{type,key:"ArrowRight",code:"ArrowRight",windowsVirtualKeyCode:39});
    assert.equal(await evaluate("range_level.valueAsNumber"),40);
    assert.equal(await evaluate("range_progress.value"),30);
    assert.equal(await evaluate("range_edits.textContent"),"1");
    await evaluate("mod._range_set(65)");
    assert.equal(await evaluate("range_level.valueAsNumber"),65);
    assert.equal(await evaluate("range_progress.value"),55);
    assert.equal(await evaluate("range_edits.textContent"),"1");
    await evaluate("mod._range_enabled(0); dispatchFromDom(rangeId,1,70)");
    assert.equal(await evaluate("range_level.disabled && range_edits.textContent==='1'"),true);
    await evaluate("mod._range_enabled(1); for (let v of [NaN,Infinity,-10,66,111]) dispatchFromDom(rangeId,1,v)");
    assert.equal(await evaluate("range_edits.textContent"),"1");
    await evaluate("range_level.value=70; range_level.dispatchEvent(new Event('input')); range_level.dispatchEvent(new Event('change'))");
    assert.equal(await evaluate("range_edits.textContent"),"2");
    assert.equal(await evaluate("range_progress.value"),60);
    assert.equal(await evaluate("originalRange===range_level && originalProgress===range_progress"),true);
    await evaluate("window.staleRange=rangeId; mod._range_include(0); mod._range_include(1); dispatchFromDom(staleRange,1,80)");
    assert.equal(await evaluate("!originalRange.isConnected && originalRange.oninput===null"),true);
    assert.equal(await evaluate("range_level.valueAsNumber"),70);
    assert.equal(await evaluate("range_edits.textContent"),"2");
    await evaluate("mod._range_imperative()");
    assert.equal(await evaluate("getComputedStyle(imperative_toolbar).gap"),"6px");
    assert.equal(await evaluate("mod._range_imperative_value()"),90);
    assert.equal(await evaluate("mod._range_imperative_edits()"),0);
    assert.equal(await evaluate("imperative_progress.position"),0.1);
    assert.equal(await evaluate("mod._spin_imperative_value()"),2.3);
    await evaluate("imperative_spin.querySelectorAll('button')[1].click()");
    assert.equal(await evaluate("mod._spin_imperative_value()"),2.8);
    assert.equal(await evaluate("mod._spin_imperative_edits()"),1);
    await evaluate("mod._spin_imperative_set(-100); mod._separator_horizontal()");
    assert.equal(await evaluate("imperative_spin.querySelector('input').value"),"-10");
    assert.equal(await evaluate("mod._spin_imperative_edits()"),1);
    assert.equal(await evaluate("imperative_separator.getAttribute('aria-orientation')"),"horizontal");
    assert.equal(await evaluate("imperative_separator.textContent"),"");
    assert.equal(await evaluate("mod._range_imperative_validate()"),1);
    assert.equal(await evaluate("imperative_slider.valueAsNumber"),20);
    await evaluate("imperative_slider.focus()");
    for (const type of ["keyDown","keyUp"])
      await call("Input.dispatchKeyEvent",{type,key:"ArrowLeft",code:"ArrowLeft",windowsVirtualKeyCode:37});
    assert.equal(await evaluate("mod._range_imperative_value()"),18);
    assert.equal(await evaluate("mod._range_imperative_progress()"),18);
    assert.equal(await evaluate("imperative_progress.value"),28);
    assert.equal(await evaluate("mod._range_imperative_edits()"),1);
    await evaluate("mod._lb_clear(); mod._range_input_commit()");
    await evaluate("split_slider.value=10; split_slider.dispatchEvent(new Event('input'))");
    assert.equal(await evaluate("split_inputs.textContent"),"1");
    assert.equal(await evaluate("split_commits.textContent"),"0");
    await evaluate("split_slider.dispatchEvent(new Event('change'))");
    assert.equal(await evaluate("split_inputs.textContent"),"1");
    assert.equal(await evaluate("split_commits.textContent"),"1");
    await evaluate("split_slider.value=20; split_slider.dispatchEvent(new Event('change'))");
    assert.equal(await evaluate("split_inputs.textContent"),"1");
    assert.equal(await evaluate("split_commits.textContent"),"2");
    await evaluate("mod._lb_clear()");
    assert.equal(await evaluate("document.getElementById('app').children.length"),0);
    assert.equal(await evaluate("!document.querySelector('[role=alert]')"),true);
  }
  async function exerciseText() {
    const field = "document.querySelector('#username')";
    assert.equal(await evaluate(field + ".placeholder"), "Username");
    assert.equal(await evaluate("document.querySelector('#password').type"), "password");
    await evaluate(`
      window.field = document.querySelector('#username');
      window.dispatchFromDom = mod._lb_event;
      mod._lb_event = (id, type, value) => {
        if (type === 4) window.editId = id;
        dispatchFromDom(id, type, value);
      };
      field.focus();
      field.dispatchEvent(new CompositionEvent('compositionstart'));
      field.value='👩‍💻';
      field.dispatchEvent(new InputEvent('input',{isComposing:true}));
    `);
    assert.equal(await evaluate("document.querySelector('#value').textContent"), "");
    await evaluate("field.dispatchEvent(new CompositionEvent('compositionend')); field.dispatchEvent(new InputEvent('input'))");
    assert.equal(await evaluate("document.querySelector('#value').textContent"), "👩‍💻");
    assert.equal(await evaluate("edits.textContent"), "1");
    await evaluate("field.value='👩‍💻e\u0301';field.dispatchEvent(new InputEvent('input'))");
    await evaluate("field.value='👩‍💻e\u0301!';field.dispatchEvent(new InputEvent('input'))");
    assert.equal(await evaluate("field.value"), "👩‍💻e\u0301");
    await evaluate("field.value='👩‍💻e\u0301a';field.dispatchEvent(new InputEvent('input'))");
    await evaluate("field.value='👩‍💻e\u0301az';field.dispatchEvent(new InputEvent('input'))");
    assert.equal(await evaluate("field.value"), "👩‍💻e\u0301a");
    assert.equal(await evaluate("edits.textContent"), "3");
    await evaluate("field.setSelectionRange(1, 1); mod._lb_flush()");
    assert.equal(await evaluate("field.selectionStart"), 1);
    await evaluate("mod._text_reset()");
    assert.equal(await evaluate("field.value"), "Reset");
    assert.equal(await evaluate("edits.textContent"), "3");
    await evaluate("mod._text_read_only(1); field.value='!'; field.dispatchEvent(new InputEvent('input'))");
    assert.equal(await evaluate("field.readOnly && field.value==='Reset'"), true);
    for (const type of ["keyDown","keyUp"])
      await call("Input.dispatchKeyEvent",{type,key:"Enter",code:"Enter",windowsVirtualKeyCode:13});
    assert.equal(await evaluate("submissions.textContent"), "1");
    await evaluate("window.staleTextId=editId; static_value.value='FixedX'; static_value.dispatchEvent(new InputEvent('input')); mod._text_read_only(0); mod._text_enabled(0)");
    assert.equal(await evaluate("static_value.value"), "FixedX");
    assert.equal(await evaluate("field.disabled"), true);
    await evaluate("mod._text_enabled(1); notes.focus(); notes.setSelectionRange(notes.value.length,notes.value.length)");
    for (const key of ["Enter","Tab"]) {
      const code=key==="Enter"?13:9;
      for (const type of ["keyDown","keyUp"]) await call("Input.dispatchKeyEvent",{type,key,code:key,windowsVirtualKeyCode:code,text:type==="keyDown"&&key==="Enter"?"\r":""});
    }
    assert.equal(await evaluate("notes.value"), "Line\n\t");
    assert.equal(await evaluate("notes_value.textContent"), "Line\n\t");
    await evaluate("window.oldText=field; mod._text_include(0); mod._text_include(1)");
    assert.equal(await evaluate("!oldText.isConnected && oldText.oninput===null"), true);
    await evaluate("dispatchFromDom(staleTextId,4,0)");
    assert.equal(await evaluate(field+".value"), "Reset");
    await evaluate("mod._text_imperative(); imperativeInput.value='👩‍💻e\u0301';imperativeInput.dispatchEvent(new InputEvent('input'))");
    assert.equal(await evaluate("imperativeValue.textContent"), "👩‍💻e\u0301");
    await evaluate("imperativeInput.value='abc';imperativeInput.dispatchEvent(new InputEvent('input')); mod._text_select()");
    assert.equal(await evaluate("imperativeInput.value"), "👩‍💻e\u0301");
    assert.equal(await evaluate("imperativeInput.selectionStart"), 0);
    assert.equal(await evaluate("imperativeInput.selectionEnd"), "👩‍💻e\u0301".length);
    await evaluate("mod._lb_clear()");
    assert.equal(await evaluate("document.getElementById('app').children.length"), 0);
    assert.equal(await evaluate("!document.querySelector('[role=alert]')"), true);
  }
  async function exerciseImperative() {
    assert.equal(await evaluate("getComputedStyle(imperative).flexDirection"), "row");
    assert.equal(await evaluate("getComputedStyle(imperative).gap"), "12px");
    assert.equal(await evaluate("getComputedStyle(count).minWidth"), "32px");
    assert.equal(await evaluate("mod._imperative_second_context_rejected()"), 1);
    assert.equal(await evaluate("mod._imperative_declarative_rejected()"), 1);
    await evaluate(`
      window.original = increment; window.originalLabel = count;
      window.dispatchFromDom = mod._lb_event;
      mod._lb_event = (id, type, value) => {
        if (!type) window.buttonId = id;
        dispatchFromDom(id, type, value);
      };
      increment.focus();
    `);
    for (const type of ["keyDown", "keyUp"])
      await call("Input.dispatchKeyEvent", {type, key:"Enter", code:"Enter", windowsVirtualKeyCode:13, text:type==="keyDown"?"\r":""});
    assert.equal(await evaluate("count.textContent"), "1");
    assert.equal(await evaluate("mod._imperative_guarded()"), 1);
    assert.equal(await evaluate("count===originalLabel && original===increment"), true);
    await evaluate("window.stale=buttonId; mod._imperative_enable(0); increment.click(); dispatchFromDom(stale,0,0)");
    assert.equal(await evaluate("increment.disabled && count.textContent==='1'"), true);
    await evaluate("mod._imperative_enable(1); mod._imperative_show(0); dispatchFromDom(stale,0,0)");
    assert.equal(await evaluate("imperative.hidden && count.textContent==='1'"), true);
    await evaluate("mod._imperative_show(1)");
    assert.equal(await evaluate("mod._imperative_replace()"), 1);
    assert.equal(await evaluate("!original.isConnected && original.onclick===null && count===originalLabel && imperative.firstElementChild===increment"), true);
    await evaluate("original.click(); dispatchFromDom(stale,0,0); increment.click()");
    assert.equal(await evaluate("count.textContent"), "2");
    await evaluate("window.replaced=increment; window.staleReplacement=buttonId; mod._lb_clear()");
    assert.equal(await evaluate("document.getElementById('app').children.length===0 && replaced.onclick===null"), true);
    assert.equal(await evaluate("mod._imperative_context_destruction()"), 1);
    assert.equal(await evaluate("document.getElementById('app').children.length"), 0);
    await evaluate("mod._imperative_restart(); dispatchFromDom(staleReplacement,0,0); replaced.click()");
    assert.equal(await evaluate("count.textContent"), "0");
    await evaluate("increment.click()");
    assert.equal(await evaluate("count.textContent"), "1");
    assert.equal(await evaluate("!document.querySelector('[role=alert]')"), true);
  }
  async function exerciseExample() {
    assert.equal(await evaluate("getComputedStyle(document.querySelector('.title')).fontSize"), "24px");
    assert.equal(await evaluate("getComputedStyle(example).borderTopWidth"), "2px");
    assert.equal(await evaluate("getComputedStyle(example).flexDirection"), "column");
    const columns = "getComputedStyle(document.querySelector('.items')).gridTemplateColumns.split(' ').length";
    assert.equal(await evaluate(columns), 3);
    await resize(390);
    assert.equal(await evaluate(columns), 1);
    await evaluate(`
      window.dispatchFromDom = mod._lb_event;
      mod._lb_event = (id, type, value) => {
        if (!type) window.buttonId = id;
        else window.sliderId = id;
        dispatchFromDom(id, type, value);
      };
      increment.click(); increment.click();
    `);
    assert.equal(await evaluate("count.textContent"), "2");
    await evaluate("window.stale=buttonId; window.row=row1; row.focus(); theme.click()");
    assert.equal(await evaluate("row===row1 && document.activeElement===row && row.parentNode.lastChild===row"), true);
    assert.equal(await evaluate("count.textContent"), "2");
    assert.equal(await evaluate("getComputedStyle(example).getPropertyValue('--accent').trim()"), "#ffc765");
    await evaluate("level.value=71; level.dispatchEvent(new Event('input'))");
    assert.equal(await evaluate("document.querySelector('progress').value"), 71);
    await evaluate("for (let v of [NaN,Infinity,-1,42.5,101]) dispatchFromDom(sliderId,1,v); mod._lb_flush()");
    assert.equal(await evaluate("document.querySelector('progress').value"), 71);
    assert.equal(await evaluate("window.old=increment; mod._lb_clear(); old.onclick===null && !old.isConnected"),true);
    await evaluate("for(let i=0;i<20;i++){mod._restart();mod._lb_clear()} mod._restart(); old.click(); dispatchFromDom(stale,0,0); mod._lb_flush()");
    assert.equal(await evaluate("count.textContent"),"0");
    await evaluate("increment.focus()");
    for (const type of ["keyDown", "keyUp"])
      await call("Input.dispatchKeyEvent", {type, key:"Enter", code:"Enter", windowsVirtualKeyCode:13, text:type==="keyDown"?"\r":""});
    assert.equal(await evaluate("count.textContent"), "1");
    assert.equal(await evaluate(`(async () => {
      const host = document.createElement("section");
      const status = document.createElement("p");
      document.body.append(host, status);
      const second = await mountLadybyte(host, status);
      host.querySelector("#increment").click();
      host.querySelector("#increment").click();
      await Promise.resolve();
      const isolated = host.querySelector("#count").textContent === "2" &&
        document.querySelector("#app #count").textContent === "1";
      second._lb_clear();
      host.remove();
      status.remove();
      return isolated;
    })()`), true);
    assert.equal(await evaluate("getComputedStyle(example).transitionDuration"), "0.2s");
    assert.equal(await evaluate("getComputedStyle(document.querySelector('.title')).animationName"), "enter");
    await call("Emulation.setEmulatedMedia", {features:[{name:"prefers-reduced-motion",value:"reduce"}]});
    assert.equal(await evaluate("getComputedStyle(example).transitionDuration"), "0s");
    await evaluate("level.value=23; level.dispatchEvent(new Event('change'))");
    assert.equal(await evaluate("document.querySelector('progress').value"), 23);
    if (process.argv[4] === "probe") {
      if (process.argv[5] === "font") {
        assert.equal(await evaluate("document.fonts.load('24px Fixture').then(f=>f.length)"),1);
        assert(requests.some(r=>r.endsWith(".ttf")));
      }
      await evaluate("mod._exercise(0)");
      assert.equal(await evaluate("mod._instances()"),1);
      assert.equal(await evaluate("safe.textContent"),"<img src=x onerror=alert(1)> ?");
      assert.equal(await evaluate("safe.children.length"),0);
      assert.equal(await evaluate("document.querySelector('img').decode().then(()=>true)"),true);
      assert.equal(await evaluate("getComputedStyle(safe).borderTopWidth"),"3px");
      assert.equal(await evaluate("getComputedStyle(document.querySelectorAll('.private')[1]).borderTopWidth"),"0px");
      await evaluate("probe.style.height='40px';probe.style.overflow='auto';probe.scrollTop=15;window.original=kind; window.same=batch;");
      assert.equal(await evaluate("probe.scrollTop"),15);
      await evaluate("batch.click()");
      assert.equal(await evaluate("probe.scrollTop"),15);
      assert.equal(await evaluate("mod._renders()"),2);
      assert.equal(await evaluate("conditional.textContent"),"2");
      assert.equal(await evaluate("kind!==original && kind.tagName==='BUTTON' && same===batch"),true);
      await evaluate("toggle.click()");
      assert.equal(await evaluate("blocked.disabled && conditional.hidden && mod._instances()===0"),true);
      await evaluate("blocked.dispatchEvent(new Event('click')); toggle.click()");
      assert.equal(await evaluate("conditional.textContent"),"2");
      assert.equal(await evaluate("mod._instances()"),1);
      for (const [mode, reason] of [[1,"Duplicate sibling key"],[2,"Unknown image"],[3,"stylesheet"]]) {
        await evaluate("mod._exercise(" + mode + ")");
        assert.equal(await evaluate("mod._instances()"),0);
        assert((await evaluate("document.querySelector('[role=alert]').textContent")).includes(reason));
        assert.equal(await evaluate("document.getElementById('app').children.length"),0);
        await evaluate("mod._restart()");
        assert.equal(await evaluate("count.textContent"),"0");
      }
    }
  }
  console.log("Browser assertions passed",requests);
  await call("Browser.close");
} finally {
  socket?.close();
  server.close();
  if (child.exitCode === null) {
    await Promise.race([once(child,"exit"),delay(500)]);
    if (child.exitCode === null) child.kill();
  }
  await rm(profile,{recursive:true,force:true,maxRetries:5,retryDelay:200});
}
