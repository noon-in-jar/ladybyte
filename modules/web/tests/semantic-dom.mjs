// Exercise the real DOM adapter independently from the WASM compiler.
import {spawnSync} from "node:child_process";
import {mkdtempSync, readFileSync, writeFileSync, rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {pathToFileURL} from "node:url";
import assert from "node:assert/strict";

const browser = process.argv[2] || "chromium";
const workspace = mkdtempSync(join(tmpdir(), "ladybyte-semantic-"));
try {
  const script = readFileSync(new URL("../dom.js", import.meta.url), "utf8")
    .replace(/window\.ladybyte = mountLadybyte\([^\n]*\);/, "");
  const host = readFileSync(new URL("../index.html", import.meta.url), "utf8");
  const styles = host.match(/<style>[\s\S]*?<\/style>/)[0];
  const html = `<!doctype html><html>${styles}<body>
<div id="app"></div><p id="status"></p><output id="result">FAILED</output>
<script>${script}</script>
<script>
  const expect = (ok, message) => {if (!ok) throw Error(message)};
  const root = document.getElementById("app");
  const adapter = bridge(root, document.getElementById("status"), {global:[],
    css:{"app://styles/theme.css":"main {color:blue}","app://direction.css":"#text-row{direction:rtl}"}, scoped:{},
    images:{"app://icon.png":"assets/icon.png"}});
  const title = document.title;
  adapter.apply(0,"headBegin","",0);
  adapter.apply(0,"headTitle","Metadata test",0);
  adapter.apply(0,"headMeta","description\\nNative and Web",0);
  adapter.apply(0,"headLink","app://styles/theme.css",0);
  adapter.apply(0,"headStyle","main {color:red}",0);
  adapter.apply(0,"headIcon","app://icon.png",0);
  adapter.apply(0,"headCommit","",0);
  expect(document.title==="Metadata test" && document.head.querySelector('meta[name=description]').content==="Native and Web", "document metadata");
  expect(document.head.querySelector('link[rel=icon]').getAttribute("href")==="assets/icon.png", "icon metadata");
  adapter.apply(0,"headBegin","",0);
  adapter.apply(0,"headTitle","Broken",0);
  adapter.apply(0,"headLink","app://missing.css",0);
  let rejected=false;
  try { adapter.apply(0,"headCommit","",0); } catch (_) { rejected=true; }
  expect(rejected && document.title==="Metadata test", "failed head must preserve previous metadata");
  const tags = ["div","span","address","article","aside","footer","header","hgroup","main","nav","section","search","figure","figcaption"];
  function make(id, kind, parent=0, index=0) {
    adapter.apply(id,"create","",kind);
    adapter.apply(id,"place",String(parent),index);
  }
  for (let i=0;i<tags.length;i++) {
    make(i+1,17+i,0,i);
    expect(root.children[i].localName===tags[i], tags[i]);
  }
  const main = root.querySelector("main");
  expect(getComputedStyle(main).color==="rgb(255, 0, 0)", "document style order");
  expect(main.getBoundingClientRect().height===0, "host sizing leaked to semantic main");
  const span = root.querySelector("[data-lb=Span]");
  expect(getComputedStyle(span).display==="inline-flex", "inline container");
  make(20,3,9,0);
  adapter.apply(20,"text","Go",0);
  const button = main.firstElementChild;
  adapter.apply(9,"text","Heading",0);
  expect(main.firstElementChild===button && main.firstChild.data==="Heading", "lost child");
  adapter.apply(9,"text","",0);
  expect(main.firstElementChild===button, "cleared child");
  adapter.apply(20,"place","2",0);
  expect(span.firstElementChild===button, "replaced child during move");
  adapter.apply(20,"remove","",0);
  for (let i=1;i<=tags.length;i++) adapter.apply(i,"remove","",0);
  expect(root.children.length===0 && document.documentElement.matches(":root"), "root ownership");
  // Raw CSS attaches to the nearest retained boundary, including the root.
  make(70,0); make(71,3,70); make(72,0,70,1);
  make(73,3,72); make(74,3,0,1);
  const panel = root.firstElementChild, scopedButton = panel.firstElementChild;
  const innerButton = panel.children[1].firstElementChild, peer = root.children[1];
  adapter.apply(70,"classes","player",0);
  adapter.apply(71,"classes","hot active",0);
  adapter.apply(71,"id","stage1_save",0);
  adapter.apply(70,"boundary","",1);
  adapter.apply(70,"scopeInline","/* plain CSS */ Panel.player, #never { padding: 16px; } Button, #never { border-radius: 8px; } Button.hot,#never {color:red} .hot.active {color:green} #stage1_save {background-color:blue} .hot.hot.hot.hot.hot.hot.hot.hot.hot.hot.hot {background-color:red}",0);
  adapter.apply(70,"finishScope","",0);
  adapter.apply(72,"boundary","",1);
  adapter.apply(72,"scopeInline","Button { border-radius: 3px; }",0);
  adapter.apply(72,"finishScope","",0);
  expect(getComputedStyle(panel).paddingLeft==="16px", "scope root");
  expect(getComputedStyle(scopedButton).borderRadius==="8px", "scope descendant");
  expect(getComputedStyle(scopedButton).color==="rgb(0, 128, 0)","nonmatching ID must not inflate list specificity");
  expect(getComputedStyle(scopedButton).backgroundColor==="rgb(0, 0, 255)","ID outranks eleven classes");
  adapter.apply(71,"classes","hot",0);
  expect(getComputedStyle(scopedButton).color==="rgb(255, 0, 0)","class mutation updates compound");
  expect(getComputedStyle(innerButton).borderRadius==="3px", "nearest boundary");
  expect(getComputedStyle(peer).borderRadius!=="8px", "scope sibling leak");
  adapter.apply(70,"boundary","",0);
  expect(getComputedStyle(scopedButton).borderRadius!=="8px", "scope removal");
  expect(panel.firstElementChild===scopedButton, "scope update retained identity");
  for (const id of [71,73,72,70,74]) adapter.apply(id,"remove","",0);
  {
    make(75,0);make(76,3,75,0);
    const schemePanel=root.firstElementChild, schemeButton=schemePanel.firstElementChild;
    adapter.apply(75,"boundary","",1);
    adapter.apply(75,"scopeInline",":scope {color-scheme:light dark;} Button {color:#123456;}",0);
    adapter.apply(75,"finishScope","",0);
    expect(getComputedStyle(schemePanel).colorScheme==="light dark" && getComputedStyle(schemeButton).colorScheme==="light dark","inherited color-scheme");
    adapter.apply(76,"css","color-scheme:only light;",0);
    expect(getComputedStyle(schemeButton).colorScheme==="light only" || getComputedStyle(schemeButton).colorScheme==="only light","explicit color scheme");
    expect(getComputedStyle(schemeButton).color==="rgb(18, 52, 86)","authored color preserved");
    adapter.apply(76,"remove","",0);adapter.apply(75,"remove","",0);
  }
  // Attribute selectors must see authored values rather than internal DOM state.
  {
    make(75,0);make(76,3,75);make(77,2,75,1);make(78,10,75,2);
    const group=root.firstElementChild, [trigger,following,toggle]=group.children;
    const wire=attrs=>Object.entries(attrs).map(([name,value])=>name+"="+Array.from(new TextEncoder().encode(value),b=>b.toString(16).padStart(2,"0")).join("")+"\\n").join("");
    adapter.apply(75,"boundary","",1);
    adapter.apply(75,"scopeInline",'Panel[data-state="Ready" s] > Button[data-value^=pre i][data-empty=""] {color:red;} Button[data-words~=two][data-locale|=en][name=save] {padding:8px;} Button[disabled] + Label {background:blue;} Button[dir=RTL] {border-radius:11px;} Button[dir=RTL s] {margin:9px;} CheckBox[checked] {color:red;} Button[class] {border-width:5px;}',0);
    adapter.apply(75,"finishScope","",0);
    adapter.apply(75,"dataAttributes",wire({"data-state":"Ready"}),0);
    adapter.apply(76,"dataAttributes",wire({"data-value":"PREfix","data-empty":"","data-words":"one two","data-locale":"en-US","data-unicode":"\\uFEFFCafé\\n"}),0);
    adapter.apply(76,"formName","save",0);
    expect(trigger.getAttribute("data-unicode")==="\\uFEFFCafé\\n","exact data attribute Unicode");
    expect(getComputedStyle(trigger).color==="rgb(255, 0, 0)","scoped attribute match and i/s flags");
    expect(getComputedStyle(trigger).paddingLeft==="8px","token and dash attribute matching");
    adapter.apply(75,"dataAttributes",wire({"data-state":"ready"}),0);
    expect(getComputedStyle(trigger).color!=="rgb(255, 0, 0)","case-sensitive attribute mutation");
    adapter.apply(76,"enabled","",0);
    expect(getComputedStyle(following).backgroundColor==="rgb(0, 0, 255)","authored disabled sibling");
    adapter.apply(76,"enabled","",1);
    expect(getComputedStyle(following).backgroundColor!=="rgb(0, 0, 255)","authored disabled reset");
    adapter.apply(76,"direction","rtl",0);
    expect(getComputedStyle(trigger).borderRadius==="11px" && getComputedStyle(trigger).marginLeft!=="9px","direction casing");
    adapter.apply(78,"checked","",1);expect(getComputedStyle(toggle).color==="rgb(255, 0, 0)","checked attribute");
    adapter.apply(78,"checked","",0);expect(getComputedStyle(toggle).color!=="rgb(255, 0, 0)","checked reset");
    adapter.apply(76,"dataAttributes","",0);expect(!trigger.hasAttribute("data-empty")&&!trigger.hasAttribute("data-unicode"),"attribute removal");
    adapter.apply(76,"classes","hot",0);expect(trigger.hasAttribute("class"),"class presence");
    adapter.apply(76,"classes","",0);expect(!trigger.hasAttribute("class"),"absent class after removal");
    for(const id of [78,77,76,75])adapter.apply(id,"remove","",0);
  }
  // Language lives in real HTML; authored [lang] is separate from inheritance.
  {
    make(75,0);make(76,0,75);make(77,3,76);
    const outer=root.firstElementChild,group=outer.firstElementChild,button=group.firstElementChild;
    adapter.apply(76,"boundary","",1);
    adapter.apply(76,"scopeInline",'Button:lang(de-DE, "fr-*") {padding:7px;} Button:lang("*-Latn") {border-radius:11px;} Button[lang="DE-de"] {margin:9px;} Button:lang("") {padding:17px;} :scope:has(> Button:lang(ar)) {padding:19px;}',0);
    adapter.apply(76,"finishScope","",0);
    adapter.apply(0,"language","de-Latn-DE",1);
    expect(getComputedStyle(button).paddingLeft==="7px"&&getComputedStyle(button).borderRadius==="11px","context language");
    expect(getComputedStyle(button).marginLeft!=="9px","inherited language is not authored");
    adapter.apply(77,"language","de-DE",1);
    expect(getComputedStyle(button).marginLeft==="9px","authored language case folding");
    adapter.apply(77,"language","",1);
    expect(getComputedStyle(button).paddingLeft==="17px","explicit unknown language");
    adapter.apply(77,"language","",0);
    expect(getComputedStyle(button).paddingLeft==="7px","language inheritance restored");
    adapter.apply(75,"language","ar-EG",1);
    expect(getComputedStyle(group).paddingLeft==="19px","language inherits beyond scope");
    adapter.apply(75,"language","",0);
    adapter.apply(0,"language","fr-CA",1);
    expect(getComputedStyle(button).paddingLeft==="7px","language change reflected");
    adapter.apply(0,"language","en-US",1);
    expect(getComputedStyle(button).paddingLeft!=="7px","nonmatching language");
    adapter.apply(0,"language","",0);
    for(const id of [77,76,75])adapter.apply(id,"remove","",0);
  }
  // Control pseudo-classes project effective state, even for logical
  // button-backed toggles and containers with no HTML disabled attribute.
  {
    make(75,0);make(76,0,75);make(77,3,76,0);make(78,10,76,1);
    make(79,2,76,2);make(80,11,76,3);make(81,12,76,4);make(82,15,76,5);
    const outer=root.firstElementChild,group=outer.firstElementChild,
      [button,toggle,label,radio,sw,spin]=group.children;
    adapter.apply(76,"boundary","",1);
    adapter.apply(76,"scopeInline",'Button:enabled {padding:7px;} Button:disabled {padding:12px;} Button[disabled] {border-radius:11px;} Label:enabled {padding:99px;} Panel:disabled {padding:97px;} CheckBox:checked + Label {padding:15px;} :scope:has(> CheckBox:checked) {padding:18px;} RadioButton:checked {border-radius:20px;} Switch:checked {padding:16px;} SpinBox:disabled {padding:19px;} Button:not(:enabled) {margin:9px;}',0);
    adapter.apply(76,"finishScope","",0);
    expect(getComputedStyle(button).paddingLeft==="7px","enabled control");
    expect(getComputedStyle(label).paddingLeft!=="99px","non-control never enabled");
    adapter.apply(75,"enabled","",0);
    expect(getComputedStyle(button).paddingLeft==="12px"&&getComputedStyle(button).marginLeft==="9px","disabled ancestor outside scope");
    expect(getComputedStyle(button).borderRadius!=="11px","authored disabled attribute stays distinct");
    expect(getComputedStyle(group).paddingLeft!=="97px","panel is not a form control");
    expect(getComputedStyle(spin).paddingLeft==="19px","custom SpinBox disabled state");
    adapter.apply(77,"enabled","",0);expect(getComputedStyle(button).borderRadius==="11px","authored disabled");
    adapter.apply(75,"enabled","",1);expect(getComputedStyle(button).paddingLeft==="12px","child still disabled");
    adapter.apply(77,"enabled","",1);expect(getComputedStyle(button).paddingLeft==="7px","child reenabled");
    adapter.apply(78,"checked","",1);
    expect(getComputedStyle(label).paddingLeft==="15px"&&getComputedStyle(group).paddingLeft==="18px","checked updates sibling and ancestor");
    adapter.apply(78,"checked","",0);
    expect(getComputedStyle(label).paddingLeft!=="15px"&&getComputedStyle(group).paddingLeft!=="18px","checked reset");
    adapter.apply(80,"checked","",1);expect(getComputedStyle(radio).borderRadius==="20px","radio state");
    adapter.apply(81,"checked","",1);expect(getComputedStyle(sw).paddingLeft==="16px","switch state");
    expect(group.children[1]===toggle,"retained state mutation");
    for(const id of [82,81,80,79,78,77,76,75])adapter.apply(id,"remove","",0);
  }
  // Nested functions retain the logical widget vocabulary and scope in
  // every argument, with CSS specificity and live browser invalidation.
  {
    root.classList.add("outside-function");
    make(75,0);make(76,3,75,0);make(77,10,75,1);make(78,2,75,2);make(79,3,75,3);make(80,2,0,1);make(81,39,75,4);
    const group=root.firstElementChild, [first,toggle,label,second,paragraph]=group.children;
    adapter.apply(76,"classes","hot",0);adapter.apply(79,"classes","hot",0);
    adapter.apply(77,"classes","hot",0);adapter.apply(80,"classes","outside-function-peer",0);
    adapter.apply(75,"boundary","",1);
    adapter.apply(75,"scopeInline",'Panel:has(> Button[data-state=ready]) {padding:9px;} Button:nth-child(2 of Button.hot) {color:red;} Button:is(.hot,#absent) {margin:8px;} Button.hot.hot {margin:3px;} Button:where(.hot,#absent) {border-radius:7px;} Button:not(.cold):has(+ CheckBox) {background:blue;} Button:is(.outside-function Button) {border-width:17px;} :scope:has(+ .outside-function-peer) {padding:33px;} Panel:has(> P a[href]) {border-radius:11px;} Button:is(:hover,.hot) {min-height:21px;}',0);
    adapter.apply(75,"finishScope","",0);
    expect(getComputedStyle(group).paddingLeft!=="33px","relative selector cannot escape scope");
    expect(getComputedStyle(second).color==="rgb(255, 0, 0)" && getComputedStyle(first).color!=="rgb(255, 0, 0)","filtered logical positions ignore toggle with same tag");
    expect(getComputedStyle(first).marginLeft==="8px","is uses strongest argument even if unmatched");
    expect(getComputedStyle(first).borderRadius==="7px","where has zero specificity");
    expect(getComputedStyle(first).backgroundColor==="rgb(0, 0, 255)","relative has matches adjacent widget");
    expect(getComputedStyle(first).borderWidth!=="17px","nested ancestor cannot escape scope");
    adapter.apply(76,"dataAttributes","data-state=7265616479\\n",0);
    expect(getComputedStyle(group).paddingLeft==="9px","has reacts to metadata change");
    adapter.apply(76,"dataAttributes","",0);
    expect(getComputedStyle(group).paddingLeft!=="9px","has resets after attribute removal");
    adapter.apply(76,"classes","cold",0);
    expect(getComputedStyle(second).color!=="rgb(255, 0, 0)" && getComputedStyle(first).backgroundColor!=="rgb(0, 0, 255)","filtered and relational selectors react to classes");
    adapter.apply(76,"classes","hot",0);adapter.apply(79,"place","75",0);
    expect(getComputedStyle(first).color==="rgb(255, 0, 0)" && group.firstElementChild===second,"filtered nth-child reacts to retained reorder");
    expect(getComputedStyle(first).minHeight==="21px","forgiving scoped selector list");
    adapter.apply(81,"richBegin","",0);adapter.apply(81,"richOpen","a",0);
    adapter.apply(81,"richAttr","href\\nhttps://example.com",0);
    adapter.apply(81,"richText","Read",0);adapter.apply(81,"richClose","",0);adapter.apply(81,"richCommit","",0);
    expect(paragraph.querySelector("a")&&getComputedStyle(group).borderRadius==="11px","has sees rich inline authored content");
    adapter.apply(81,"text","Plain",0);expect(getComputedStyle(group).borderRadius!=="11px","has follows rich removal");
    for(const id of [81,80,79,78,77,76,75])adapter.apply(id,"remove","",0);
    root.classList.remove("outside-function");
  }
  // Relationship selectors use authored order, not visual layout.
  {
  root.classList.add("outside");
  make(80,0); adapter.apply(80,"classes","group",0);
  make(81,3,80,0);adapter.apply(81,"classes","trigger",0);
  make(82,2,80,1);make(83,0,80,2);make(84,3,83,0);
  const group=root.firstElementChild, trigger=group.children[0],
    following=group.children[1], nested=group.children[2], target=nested.firstElementChild;
  adapter.apply(80,"boundary","",1);
  adapter.apply(80,"scopeInline",":scope > Button {padding:7px;} Panel.group Button {color:blue;} Button.trigger + Label {background:red;} Button.trigger ~ Panel > Button {margin:4px;} .outside Button {color:red;}",0);
  adapter.apply(80,"finishScope","",0);
  expect(getComputedStyle(trigger).paddingLeft==="7px","scope root child selector");
  expect(getComputedStyle(target).color==="rgb(0, 0, 255)","descendant alias and scope cutoff");
  expect(getComputedStyle(following).backgroundColor==="rgb(255, 0, 0)","adjacent sibling");
  expect(getComputedStyle(target).marginLeft==="4px","general sibling and child chain");
  adapter.apply(81,"classes","other",0);
  expect(getComputedStyle(following).backgroundColor!=="rgb(255, 0, 0)","sibling class invalidation");
  adapter.apply(81,"classes","trigger",0);
  adapter.apply(81,"place","80",2);
  expect(group.children[2]===trigger && getComputedStyle(following).backgroundColor!=="rgb(255, 0, 0)" && getComputedStyle(target).marginLeft!=="4px","keyed sibling reorder");
  adapter.apply(81,"place","80",0);
  expect(getComputedStyle(target).marginLeft==="4px","sibling restore");
  adapter.apply(81,"remove","",0);
  expect(getComputedStyle(target).marginLeft!=="4px","sibling removal");
  for(const id of [84,83,82,80]) adapter.apply(id,"remove","",0);
  root.classList.remove("outside");
  }
  {
    make(80,0);make(81,3,80,0);make(82,10,80,1);make(83,3,80,2);
    make(84,2,80,3);make(85,0,80,4);make(86,2,80,5);
    const group=root.firstElementChild, [first,toggle,second,label,empty,next]=group.children;
    adapter.apply(85,"classes","empty-parent",0);
    adapter.apply(80,"boundary","",1);
    adapter.apply(80,"scopeInline",":scope > Button:nth-of-type(2) {color:red;} :scope > :nth-child(2) {padding:8px;} Label:empty {background:blue;} Panel.empty-parent:empty + Label {color:green;} Button:nth-last-of-type(1) {margin:9px;}",0);
    adapter.apply(80,"finishScope","",0);
    expect(getComputedStyle(second).color==="rgb(255, 0, 0)" && getComputedStyle(first).color!=="rgb(255, 0, 0)","logical Button type vs CheckBox");
    expect(getComputedStyle(toggle).paddingLeft==="8px","nth-child uses authored order");
    expect(getComputedStyle(second).marginLeft==="9px","nth-last-of-type");
    expect(getComputedStyle(label).backgroundColor==="rgb(0, 0, 255)","empty label");
    adapter.apply(84,"text"," ",0);expect(getComputedStyle(label).backgroundColor!=="rgb(0, 0, 255)","whitespace is text");
    adapter.apply(84,"text","",0);expect(getComputedStyle(label).backgroundColor==="rgb(0, 0, 255)","empty restored");
    expect(getComputedStyle(next).color==="rgb(0, 128, 0)","empty sibling");
    make(87,2,85,0);expect(getComputedStyle(next).color!=="rgb(0, 128, 0)","empty ancestor invalidation");
    adapter.apply(87,"remove","",0);expect(getComputedStyle(next).color==="rgb(0, 128, 0)","emptiness restored");
    adapter.apply(83,"place","80",0);expect(getComputedStyle(first).color==="rgb(255, 0, 0)","type order after move");
    adapter.apply(83,"remove","",0);expect(getComputedStyle(first).color!=="rgb(255, 0, 0)","type order after removal");
    for(const id of [86,85,84,82,81,80]) adapter.apply(id,"remove","",0);
  }
  // Explicit Window projects onto the one existing document root.
  const realHtml = document.documentElement, realBody = document.body;
  realHtml.lang = "en";
  realBody.className = "prior";
  const hostStatus = document.getElementById("status");
  make(42,31); make(43,32,42);
  adapter.apply(42,"classes","window-test",0);
  adapter.apply(43,"classes","body-test",0);
  const blocks = ["h1","h2","h3","h4","h5","h6","p","pre","blockquote","br","hr"];
  for (let i=0;i<blocks.length;i++) {
    make(44+i,33+i,43,i);
    adapter.apply(44+i,"text","Text",0);
    expect(root.children[i].localName===blocks[i], "real "+blocks[i]);
  }
  expect(document.documentElement===realHtml && realHtml.matches(":root.window-test[data-lb=Window]"), "existing document root");
  expect(document.body===realBody && realBody.matches(".body-test[data-lb=Body]"), "existing document body");
  expect(realHtml.lang==="en" && hostStatus.isConnected, "host state preserved");
  expect(root.children[0].textContent==="Text" && root.children[9].textContent==="", "text and void elements");
  adapter.apply(44,"text","New",0);
  expect(root.children[0].textContent==="New", "heading updates");
  // The internal safe-area host is transparent to Body child selectors.
  adapter.apply(43,"boundary","",1);
  adapter.apply(43,"scopeInline",":scope > H1 {margin-left:9px;} Body.body-test > H2 {color:red;} :scope:has(> H1) {border-radius:11px;}",0);
  adapter.apply(43,"finishScope","",0);
  expect(getComputedStyle(root.children[0]).marginLeft==="9px","Body child through safe-area host");
  expect(getComputedStyle(root.children[1]).color==="rgb(255, 0, 0)","Body type/class child");
  expect(getComputedStyle(realBody).borderRadius==="11px","Body relative has through safe-area host");
  adapter.apply(43,"boundary","",0);
  // Imperative replacement creates the new root before destroying old one.
  make(60,0,0,0);
  for (let i=0;i<blocks.length;i++) adapter.apply(44+i,"remove","",0);
  adapter.apply(43,"remove","",0); adapter.apply(42,"remove","",0);
  expect(root.children.length===1 && root.firstElementChild.dataset.lb==="Panel", "ordinary root retained");
  expect(realHtml.lang==="en" && !realHtml.hasAttribute("data-lb") && !realHtml.className, "root restored");
  expect(realBody.className==="prior" && hostStatus.isConnected, "body restored");
  adapter.apply(60,"remove","",0);
  adapter.apply(0,"reset","",0);
  expect(document.title===title && !document.head.querySelector("meta[name=description]")
    && !document.head.querySelector("link[rel=icon]"), "metadata restoration");
  make(31,0); adapter.apply(31,"orientation","",0);
  make(32,3,31,0); make(33,3,31,1); make(34,3,31,2);
  const row = root.firstElementChild;
  const [one,two,three] = row.children;
  one.textContent="1"; two.textContent="2"; three.textContent="3";
  const x = el => el.getBoundingClientRect().x;
  expect(x(one)<x(two) && x(two)<x(three),"LTR order");
  one.focus();
  adapter.apply(0,"direction","rtl",0);
  expect(document.documentElement.dir==="rtl" && x(one)>x(two) && x(two)>x(three),"RTL order");
  expect(row.firstElementChild===one && document.activeElement===one,"RTL changed identity/focus");
  adapter.apply(31,"direction","ltr",0);
  expect(x(one)<x(two),"subtree override");
  adapter.apply(31,"css","direction: rtl",0);
  adapter.apply(31,"orientation","",0);
  expect(x(one)>x(two),"author CSS overrides dir");
  adapter.apply(31,"css","",0);
  adapter.apply(31,"orientation","",0);
  adapter.apply(31,"direction","",0);
  const directionSheet=document.createElement("style");
  directionSheet.textContent=":root{direction:ltr}";
  document.head.append(directionSheet);
  expect(x(one)<x(two),"document root CSS overrides default direction");
  directionSheet.remove();
  expect(x(one)>x(two),"inherited direction restored");
  adapter.apply(0,"direction","ltr",0);
  expect(x(one)<x(two),"live LTR switch");
  make(40,0,0,1); adapter.apply(40,"id","text-row",0);
  make(41,2,40,0); make(42,8,40,1); make(43,9,40,2);
  const group=root.lastElementChild;
  const [label,input,area]=group.children;
  adapter.apply(41,"css","display:block;width:200px",0);
  adapter.apply(41,"text","English\\nשלום\\nالعربية",0);
  const paragraphX = offset => {
    const range=document.createRange();
    range.setStart(label.firstChild,offset); range.setEnd(label.firstChild,offset+1);
    return range.getBoundingClientRect().x-label.getBoundingClientRect().x;
  };
  expect(paragraphX(0)<5 && paragraphX(8)>100 && paragraphX(13)>100,"independent paragraph alignment");
  adapter.apply(0,"direction","rtl",0);
  expect(paragraphX(0)<5 && paragraphX(8)>100,"locale must not force text");
  adapter.apply(42,"textValue","English",0);
  input.focus(); input.setSelectionRange(2,4);
  expect(getComputedStyle(input).direction==="ltr","Latin input in RTL locale");
  input.value="שלום"; input.setSelectionRange(1,2);
  input.dispatchEvent(new Event("input"));
  expect(getComputedStyle(input).direction==="rtl" && input.selectionStart===1 && input.selectionEnd===2,"auto input direction preserves selection");
  adapter.apply(42,"textValue","123",0);
  expect(getComputedStyle(input).direction==="rtl","neutral text inherits layout");
  adapter.apply(43,"textValue","English\\nالعربية",0);
  expect(getComputedStyle(area).unicodeBidi==="plaintext","textarea per-paragraph bidi");
  adapter.apply(40,"direction","ltr",0);
  expect(paragraphX(8)<100 && getComputedStyle(area).unicodeBidi==="isolate","explicit subtree direction");
  adapter.apply(40,"direction","",0);
  expect(paragraphX(8)>100,"clearing explicit direction restores auto");
  adapter.apply(41,"css","display:block;width:200px;direction:ltr",0);
  expect(paragraphX(8)<100,"inline CSS direction override");
  adapter.apply(41,"css","display:block;width:200px",0);
  adapter.apply(0,"global","app://direction.css",0);
  expect(paragraphX(0)>100 && getComputedStyle(area).unicodeBidi==="isolate","author sheet direction inherited");
  adapter.apply(31,"css","padding:1px 2px 3px 4px;padding-inline:8px 9px;padding-left:12px;direction:rtl;inline-size:60px;min-inline-size:80px;border-inline-start:2px solid red",0);
  let logical=getComputedStyle(row);
  expect(logical.paddingLeft==="12px" && logical.paddingRight==="8px" && logical.borderRightWidth==="2px","logical mapping and cascade");
  adapter.apply(31,"css","padding:1px 2px 3px 4px;--edge:11px;padding-inline-start:var(--edge);direction:ltr",0);
  logical=getComputedStyle(row);
  expect(logical.paddingLeft==="11px" && logical.paddingRight==="2px","logical variable mapping");
  adapter.apply(40,"boundary","",1);
  adapter.apply(40,"scopeInline","Label:dir(rtl) {padding:7px; direction:ltr} TextInput:dir(rtl) {padding:11px} TextInput[dir=rtl] {border-radius:19px} :scope:has(> TextInput:dir(rtl)) {padding:23px}",0);
  adapter.apply(40,"finishScope","",0);
  adapter.apply(41,"text","فارسی",0);
  expect(getComputedStyle(label).paddingLeft==="7px" && getComputedStyle(label).direction==="ltr","semantic direction independent of author CSS");
  adapter.apply(42,"textValue","123 שלום",0);
  expect(getComputedStyle(input).paddingLeft==="11px" && getComputedStyle(group).paddingLeft==="23px","semantic direction auto and relational selector");
  expect(getComputedStyle(input).borderRadius!=="19px","auto is not authored dir");
  adapter.apply(42,"textValue","English",0);
  expect(getComputedStyle(input).paddingLeft!=="11px" && getComputedStyle(group).paddingLeft!=="23px","value change invalidates selector");
  adapter.apply(42,"textValue","123",0);
  expect(getComputedStyle(input).paddingLeft==="11px","neutral inherits RTL context");
  adapter.apply(40,"direction","ltr",0);
  expect(getComputedStyle(label).paddingLeft!=="7px" && getComputedStyle(input).paddingLeft!=="11px","authored subtree overrides auto");
  adapter.apply(42,"direction","rtl",0);
  expect(getComputedStyle(input).borderRadius==="19px","authored dir distinct from inherited direction");
  adapter.apply(42,"direction","",0); adapter.apply(40,"direction","",0);
  adapter.apply(0,"direction","ltr",0); adapter.apply(42,"textValue","שלום",0);
  expect(getComputedStyle(input).paddingLeft==="11px","RTL value in LTR context");
  adapter.apply(42,"password","",1);
  expect(getComputedStyle(input).paddingLeft!=="11px","password direction must not leak");
  adapter.apply(42,"password","",0);
  expect(getComputedStyle(input).paddingLeft==="11px","clearing password restores semantic direction");
  input.value="English"; input.dispatchEvent(new Event("input"));
  expect(getComputedStyle(input).paddingLeft!=="11px","user input invalidates direction");
  adapter.apply(40,"scopeInline","Label:dir(future) {padding:99px} Label:dir(ltr) {padding:17px} bdi:dir(rtl) {color:#123456} span:dir(ltr) {color:#654321}",0);
  adapter.apply(40,"finishScope","",0);
  adapter.apply(41,"richBegin","",0);
  adapter.apply(41,"richOpen","bdi",0);adapter.apply(41,"richText","שלום",0);adapter.apply(41,"richClose","",0);
  adapter.apply(41,"richOpen","span",0);adapter.apply(41,"richText","English",0);adapter.apply(41,"richClose","",0);
  adapter.apply(41,"richCommit","",0);
  expect(getComputedStyle(label).paddingLeft==="17px","inline isolate cannot set the host's direction");
  expect(getComputedStyle(label.querySelector("bdi")).color==="rgb(18, 52, 86)"&&getComputedStyle(label.querySelector("span")).color==="rgb(101, 67, 33)","rich inline direction selectors");

  adapter.apply(0,"reset","",0);
  expect(!document.documentElement.hasAttribute("dir"),"reset leaked direction");
  // Material foundation is opt-in and root scoped. Applying and clearing a
  // theme keeps the same DOM nodes and leaves all authored properties intact.
  make(30,0); make(31,3,30,0); make(32,1,30,1);
  for (const [i, kind] of [5,6,8,9,10,11,12,13,14,15,16].entries()) make(40+i,kind,30,i+2);
  const check = root.querySelector("[data-lb=CheckBox]");
  const radio = root.querySelector("[data-lb=RadioButton]");
  const toggle = root.querySelector("[data-lb=Switch]");
  const field = root.querySelector("[data-lb=TextInput]");
  const spin = root.querySelector("[data-lb=SpinBox]");
  const slider = root.querySelector("[data-lb=Slider]");
  const progress = root.querySelector("[data-lb=ProgressBar]");
  const select = root.querySelector("[data-lb=Select]");
  const btn = root.querySelector("[data-lb=Button]");
  const nativeColor = getComputedStyle(btn).backgroundColor;
  const otherRoot = document.createElement("div");
  document.body.append(otherRoot);
  const otherStatus = document.createElement("p");
  const other = bridge(otherRoot, otherStatus, {global:[],css:{},scoped:{}});
  other.apply(1,"create","",3); other.apply(1,"place","0",0);
  const palette = scheme => "--lb-theme-primary:" + (scheme === "dark" ? "rgb(208,188,255)" : "rgb(103,80,164)") +
    ";--lb-theme-on-primary:" + (scheme === "dark" ? "rgb(56,30,114)" : "white") +
    ";--lb-theme-surface:white;--lb-theme-on-surface:black;--lb-theme-surface-container:#eee;" +
    "--lb-theme-body-size:16px;--lb-theme-label-size:14px;--lb-theme-radius-large:24px;" +
    "--lb-theme-radius-small:8px;--lb-theme-spacing:8px;--lb-theme-control-height:40px;" +
    "--lb-theme-outline:#79747e;--lb-theme-outline-variant:#cac4d0;--lb-theme-on-surface-variant:#49454f;" +
    "--lb-theme-primary-container:#eaddff;--lb-theme-on-primary-container:#21005d;" +
    "--lb-theme-disabled-content-opacity:38%;--lb-theme-disabled-container-opacity:12%;" +
    "--lb-theme-hover-opacity:8%;--lb-theme-pressed-opacity:12%;--lb-theme-scheme:" + scheme + ";";
  adapter.apply(0,"theme",palette("light"),0);
  expect(getComputedStyle(btn).backgroundColor === "rgb(103, 80, 164)", "theme palette not applied");
  expect(getComputedStyle(otherRoot.firstElementChild).backgroundColor === nativeColor, "theme escaped host");
  expect(getComputedStyle(field).borderRadius === "8px" && getComputedStyle(field).minHeight === "40px", "field treatment");
  expect(getComputedStyle(select).borderRadius === "8px" && getComputedStyle(spin).borderRadius === "8px", "choice/stepper treatment");
  expect(getComputedStyle(slider).accentColor === "rgb(103, 80, 164)", "range accent");
  adapter.apply(41,"value","",0);
  expect(progress.hasAttribute("value") && progress.position === 0 && getComputedStyle(progress).height === "4px", "zero progress");
  const labelColor = getComputedStyle(check).color;
  adapter.apply(44,"checked","",1);
  adapter.apply(45,"checked","",1);
  adapter.apply(46,"checked","",1);
  expect(getComputedStyle(check,"::before").backgroundColor === "rgb(103, 80, 164)", "checked fill");
  expect(getComputedStyle(check).color === labelColor, "checked text color changed");
  expect(getComputedStyle(radio,"::before").borderColor === "rgb(103, 80, 164)", "radio indicator");
  expect(getComputedStyle(toggle,"::before").backgroundImage.includes("rgb(255, 255, 255)"), "switch thumb");
  adapter.apply(30,"enabled","",0);
  expect(getComputedStyle(check).color !== labelColor, "ancestor disabled state");
  adapter.apply(30,"enabled","",1);
  expect(getComputedStyle(check).color === labelColor, "disabled state restored");
  expect(getComputedStyle(check,"::before").backgroundColor === "rgb(103, 80, 164)", "checked state retained");

  btn.focus();
  adapter.apply(0,"theme",palette("dark"),1);
  expect(document.activeElement === btn && root.querySelector("[data-lb=Button]") === btn, "lost focus or identity");
  expect(getComputedStyle(btn).backgroundColor === "rgb(208, 188, 255)", "dark palette not applied");
  expect(getComputedStyle(check,"::before").backgroundColor === "rgb(208, 188, 255)", "dark checked indicator");
  const authored = document.createElement("style");
  authored.textContent = "[data-lb=Button] { background: red; border-radius: 3px; } [data-lb=TextInput] { color: red; border-radius: 2px; min-height: 10px; }";
  document.head.append(authored);
  expect(getComputedStyle(btn).backgroundColor === "rgb(255, 0, 0)" && getComputedStyle(btn).borderRadius === "3px", "author cascade");
  expect(getComputedStyle(field).color === "rgb(255, 0, 0)" && getComputedStyle(field).borderRadius === "2px" && getComputedStyle(field).minHeight === "10px", "field author cascade");
  adapter.apply(0,"theme","",2);
  expect(!root.hasAttribute("data-lb-theme") && getComputedStyle(btn).backgroundColor === "rgb(255, 0, 0)", "theme reset or author styles lost");
  authored.remove();
  expect(getComputedStyle(btn).backgroundColor === nativeColor, "native appearance not restored");
  adapter.apply(0,"theme",palette("light"),0);
  adapter.apply(0,"reset","",0);
  expect(!root.hasAttribute("data-lb-theme") && !root.style.getPropertyValue("--lb-theme-primary"), "theme leaked across root reset");
  // Combined document, theme, scoped stylesheet, vars, logical props and text direction.
  adapter.apply(0,"theme",palette("light"),0);
  adapter.apply(0,"direction","rtl",0);
  adapter.apply(0,"headBegin","",0);
  adapter.apply(0,"headStyle","h1 { --space: 13px; padding-inline-start:var(--space); color:red }",0);
  adapter.apply(0,"headCommit","",0);
  make(80,31); make(81,32,80);
  make(82,33,81); adapter.apply(82,"text","English",0);
  adapter.apply(82,"direction","rtl",0);
  const titleNode=root.querySelector("h1");
  expect(titleNode.localName==="h1" && getComputedStyle(titleNode).paddingRight==="13px", "document logical direction");
  expect(getComputedStyle(titleNode).color==="rgb(255, 0, 0)", "document author override of theme");
  expect(getComputedStyle(root).backgroundColor==="rgb(255, 255, 255)", "document theme host");
  adapter.apply(82,"direction","",0);
  expect(getComputedStyle(titleNode).direction==="ltr", "semantic text automatic direction");
  adapter.apply(0,"reset","",0);
  expect(!root.hasAttribute("data-lb-document-host") && !root.hasAttribute("data-lb-theme") && !document.documentElement.hasAttribute("dir"),"combined reset");
  make(90,39);
  adapter.apply(90,"richBegin","",0);
  adapter.apply(90,"richText","Hello ",0);
  adapter.apply(90,"richOpen","strong",0);
  adapter.apply(90,"richText","bold ",0);
  adapter.apply(90,"richOpen","em",0);
  adapter.apply(90,"richText","nested",0);
  adapter.apply(90,"richClose","",0);
  adapter.apply(90,"richClose","",0);
  adapter.apply(90,"richOpen","br",0); adapter.apply(90,"richClose","",0);
  adapter.apply(90,"richOpen","bdi",0); adapter.apply(90,"richAttr","dir\\nrtl",0);
  adapter.apply(90,"richText","שלום",0); adapter.apply(90,"richClose","",0);
  adapter.apply(90,"richOpen","mark",0); adapter.apply(90,"richText","<script>",0);
  adapter.apply(90,"richClose","",0); adapter.apply(90,"richCommit","",0);
  const rich=root.querySelector("p:has(strong)");
  expect(rich && rich.querySelector("strong em").textContent==="nested", "nested rich text");
  expect(rich.querySelector("bdi").dir==="rtl" && rich.querySelector("br"), "direction and break");
  expect(rich.querySelector("mark").textContent==="<script>" && !rich.querySelector("script"), "safe text");
  expect(getComputedStyle(rich.querySelector("strong")).fontWeight === "700", "native HTML bold");
  document.documentElement.style.fontSize="16px";
  adapter.apply(90,"boundary","",1);
  adapter.apply(90,"scopeInline","p {--ink:#345678;font-size:20px} p > strong {font-size:1.25em;color:red} p strong > span {text-decoration:underline} .word {color:var(--ink)} #word {color:blue}",0);
  adapter.apply(90,"finishScope","",0);
  adapter.apply(90,"richBegin","",0);
  adapter.apply(90,"richOpen","strong",0);
  adapter.apply(90,"richOpen","span",0);
  adapter.apply(90,"richAttr","class\\nword",0);
  adapter.apply(90,"richAttr","id\\nword",0);
  adapter.apply(90,"richAttr","style\\ncolor:var(--ink);font-weight:normal;background-color:#abcdef;font-size:1.5rem",0);
  adapter.apply(90,"richText","styled",0);
  adapter.apply(90,"richClose","",0); adapter.apply(90,"richClose","",0);
  adapter.apply(90,"richCommit","",0);
  const inline = rich.querySelector("#word");
  expect(inline?.hasAttribute("data-lb-inline") && inline.className==="word","retained rich CSS identity");
  const inlineStyle=getComputedStyle(inline);
  expect(inlineStyle.color==="rgb(52, 86, 120)" && inlineStyle.fontSize==="24px"
    && inlineStyle.fontWeight==="400" && inlineStyle.textDecorationLine==="underline"
    && inlineStyle.backgroundColor==="rgb(171, 205, 239)","rich CSS scoped cascade");
  document.documentElement.style.fontSize="20px";
  expect(getComputedStyle(inline).fontSize==="30px", "rem recomputes after root font change");
  expect(getComputedStyle(rich.querySelector("strong")).fontSize==="25px", "em uses parent font");
  adapter.apply(90,"richBegin","",0);adapter.apply(90,"richOpen","strong",0);
  adapter.apply(90,"richOpen","span",0);adapter.apply(90,"richAttr","style\\nfont-size:80%",0);
  adapter.apply(90,"richText","percentage",0);adapter.apply(90,"richClose","",0);
  adapter.apply(90,"richClose","",0);adapter.apply(90,"richCommit","",0);
  expect(getComputedStyle(rich.querySelector("strong span")).fontSize==="20px", "font percentage uses parent font");
  document.documentElement.style.removeProperty("font-size");
  const currentInline=rich.querySelector("strong span");
  let badStyle=false; adapter.apply(90,"richBegin","",0); adapter.apply(90,"richOpen","span",0);
  try { adapter.apply(90,"richAttr","style\\nbackground-color:url(https://example.com/a)",0); } catch { badStyle=true; }
  expect(badStyle && rich.querySelector("strong span")===currentInline, "invalid rich CSS transaction");
  const previous = rich.innerHTML;
  adapter.apply(90,"richBegin","",0);
  let invalid=false;
  try { adapter.apply(90,"richOpen","script",0); } catch { invalid=true; }
  expect(invalid && rich.innerHTML===previous, "invalid rich transaction leaves current content");
  adapter.apply(90,"text",rich.textContent,0);
  expect(rich.children.length===0, "plain replacement removes rich structure, even equal text");
  adapter.apply(90,"richBegin","",0);
  adapter.apply(90,"richOpen","ruby",0);
  adapter.apply(90,"richText","語",0);
  adapter.apply(90,"richOpen","rp",0); adapter.apply(90,"richText","(",0); adapter.apply(90,"richClose","",0);
  adapter.apply(90,"richOpen","rt",0); adapter.apply(90,"richText","ご",0); adapter.apply(90,"richClose","",0);
  adapter.apply(90,"richOpen","rp",0); adapter.apply(90,"richText",")",0); adapter.apply(90,"richClose","",0);
  adapter.apply(90,"richClose","",0);
  adapter.apply(90,"richCommit","",0);
  const ruby=rich.querySelector("ruby"), rt=ruby.querySelector("rt");
  expect(rt.textContent==="ご" && ruby.firstChild.data==="語", "real ruby base and annotation");
  expect(getComputedStyle(ruby.querySelector("rp")).display==="none", "ruby fallback hidden");
  const baseRange=document.createRange(); baseRange.selectNode(ruby.firstChild);
  expect(rt.getBoundingClientRect().top < baseRange.getBoundingClientRect().top, "visible ruby above base");
  const oldRuby=rich.innerHTML;
  adapter.apply(90,"richBegin","",0);
  invalid=false;
  try { adapter.apply(90,"richOpen","rt",0); } catch { invalid=true; }
  expect(invalid && rich.innerHTML===oldRuby, "standalone rt rejected atomically");
  adapter.apply(90,"richBegin","",0);
  adapter.apply(90,"richOpen","ruby",0);
  adapter.apply(90,"richOpen","rt",0); adapter.apply(90,"richText","orphan",0); adapter.apply(90,"richClose","",0);
  invalid=false;
  try { adapter.apply(90,"richClose","",0); } catch { invalid=true; }
  expect(invalid && rich.innerHTML===oldRuby, "missing ruby base rejected atomically");
  const activations = [];
  adapter.attach({_lb_event:(...args)=>activations.push(args),_lb_flush:()=>{},_lb_viewport:()=>{}});
  function anchors(href="/lesson") {
    adapter.apply(90,"richBegin","",0);
    adapter.apply(90,"richText","Read ",0);
    adapter.apply(90,"richOpen","a",0);
    adapter.apply(90,"richAttr","href\\n"+href,0);
    adapter.apply(90,"richOpen","strong",0);
    adapter.apply(90,"richText","lesson",0);
    adapter.apply(90,"richClose","",0);
    adapter.apply(90,"richClose","",0);
    adapter.apply(90,"richOpen","a",0);
    adapter.apply(90,"richAttr","href\\n#review",0);
    adapter.apply(90,"richText","review",0);
    adapter.apply(90,"richClose","",0);
    adapter.apply(90,"richCommit","",0);
  }
  anchors();
  let links = rich.querySelectorAll("a[href]");
  expect(links.length===2 && links[0].querySelector("strong"),"actual nested HTML anchors");
  adapter.apply(90,"scopeInline","a:any-link {color:#123456} a:link {color:#234567} a:visited {color:red} :scope:has(a:link) {border-radius:13px}",0);
  adapter.apply(90,"finishScope","",0);
  expect([...links].every(a=>getComputedStyle(a).color==="rgb(35, 69, 103)")&&
    getComputedStyle(rich).borderTopLeftRadius==="13px","privacy-safe authored link selectors in scoped CSS");
  let click = new MouseEvent("click",{bubbles:true,cancelable:true});
  links[0].dispatchEvent(click);
  expect(click.defaultPrevented && JSON.stringify(activations)==="[[90,10,0]]","explicit host-mediated link activation");
  links[1].focus(); anchors();
  links = rich.querySelectorAll("a[href]");
  expect(document.activeElement===links[1],"retained inline focus across text updates");
  links[1].click();
  expect(activations.at(-1)[2]===1,"second link activation");
  adapter.apply(90,"enabled","",0);
  links[0].click();
  expect(activations.length===2,"disabled link not activated");
  adapter.apply(90,"enabled","",1);
  let unsafe=false;
  try { anchors("javascript:alert(1)"); } catch { unsafe=true; }
  expect(unsafe && rich.querySelector("a").getAttribute("href")==="/lesson","unsafe href rejected atomically");
  adapter.apply(90,"richBegin","",0);
  adapter.apply(90,"richOpen","a",0);
  adapter.apply(90,"richAttr","href\\n#kan",0);
  adapter.apply(90,"richAttr","class\\nlesson-link",0);
  adapter.apply(90,"richAttr","style\\n--reading:#123456",0);
  adapter.apply(90,"richOpen","ruby",0);
  adapter.apply(90,"richAttr","style\\nfont-size:28px",0);
  adapter.apply(90,"richText","漢",0);
  adapter.apply(90,"richOpen","rt",0);
  adapter.apply(90,"richAttr","id\\nreading",0);
  adapter.apply(90,"richAttr","style\\nfont-size:12px;color:var(--reading)",0);
  adapter.apply(90,"richText","かん",0);
  adapter.apply(90,"richClose","",0);adapter.apply(90,"richClose","",0);adapter.apply(90,"richClose","",0);
  adapter.apply(90,"richCommit","",0);
  expect(rich.querySelector("a ruby rt")?.textContent==="かん","link contains actual ruby");
  expect(getComputedStyle(rich.querySelector("a ruby")).fontSize==="28px"
    && getComputedStyle(rich.querySelector("#reading")).fontSize==="12px"
    && getComputedStyle(rich.querySelector("#reading")).color==="rgb(18, 52, 86)","linked ruby CSS");
  rich.querySelector("a").click();
  expect(activations.at(-1)[2]===0,"linked ruby activation");
  adapter.apply(90,"richBegin","",0);
  adapter.apply(90,"richOpen","ruby",0);
  let innerLink=false;
  try { adapter.apply(90,"richOpen","a",0); } catch { innerLink=true; }
  expect(innerLink && rich.querySelector("a ruby"),"inner ruby links rejected atomically");
  adapter.apply(0,"reset","",0);
  make(201,0); make(202,15,201,0); make(203,2,201,1);make(204,5,201,2);make(205,6,201,3);make(206,55,201,4);
  adapter.apply(202,"min","",-10);adapter.apply(202,"max","",10);adapter.apply(202,"value","",2.5);
  adapter.apply(201,"boundary","",1);
  adapter.apply(201,"scopeInline","SpinBox:in-range {padding:7px} SpinBox:out-of-range {padding:9px} SpinBox:out-of-range + Label {padding:17px} :scope:has(> SpinBox:out-of-range) {padding:19px} Slider:in-range {border-radius:11px} ProgressBar:in-range, Meter:in-range {border-radius:99px}",0);
  adapter.apply(201,"finishScope","",0);
  const number=root.querySelector("[data-lb=SpinBox]"),numberField=number.querySelector("input"),rangeLabel=root.querySelector("[data-lb=Label]"),rangeSlider=root.querySelector("[data-lb=Slider]"),rangeProgress=root.querySelector("[data-lb=ProgressBar]"),rangeMeter=root.querySelector("[data-lb=Meter]");
  const rangeStyle=n=>getComputedStyle(n);
  const draft=text=>{numberField.value=text;numberField.dispatchEvent(new Event("input",{bubbles:true}));};
  expect(rangeStyle(number).paddingLeft==="7px"&&rangeStyle(rangeSlider).borderRadius==="11px","bounded controls in range");
  expect(rangeStyle(rangeProgress).borderRadius!=="99px"&&rangeStyle(rangeMeter).borderRadius!=="99px","noneditable metrics do not match range");
  const count=activations.length;
  draft("-");expect(number.dataset.lbRangeState==="none","partial decimal neutral");
  draft("-19");expect(rangeStyle(number).paddingLeft==="9px"&&rangeStyle(rangeLabel).paddingLeft==="17px"&&rangeStyle(root.firstElementChild).paddingLeft==="19px","range draft and relational invalidation");
  expect(activations.length===count,"draft does not emit a value event");
  adapter.apply(202,"min","",-20);expect(rangeStyle(number).paddingLeft==="7px","changing bound reclassifies draft");
  adapter.apply(202,"min","",-10);
  numberField.dispatchEvent(new CompositionEvent("compositionstart"));
  expect(number.dataset.lbRangeState==="none","marked draft neutral");
  numberField.dispatchEvent(new CompositionEvent("compositionend"));
  expect(number.dataset.lbRangeState==="out-of-range","completed composition reclassifies");
  adapter.apply(202,"spinRestore","",0);
  expect(rangeStyle(number).paddingLeft==="7px"&&numberField.value==="2.5","restore committed value");
  draft("99");adapter.apply(202,"value","",1.25);
  expect(rangeStyle(number).paddingLeft==="7px"&&numberField.value==="1.25","programmatic update restores committed value");
  draft("99");adapter.apply(201,"enabled","",0);
  expect(rangeStyle(number).paddingLeft!=="9px"&&rangeStyle(rangeSlider).borderRadius!=="11px","disabled ancestors exclude range candidates");
  adapter.apply(201,"enabled","",1);
  numberField.dispatchEvent(new Event("blur"));
  expect(rangeStyle(number).paddingLeft==="7px","blur discards draft");
  adapter.apply(201,"scopeInline","SpinBox:focus {padding:31px} SpinBox:focus-visible {border-radius:21px} SpinBox:focus + Label {padding:33px} :scope:focus-within {padding:34px} :scope:has(> SpinBox:focus) {border-radius:35px} Slider:focus {padding:36px}",0);
  adapter.apply(201,"finishScope","",0);
  numberField.focus();
  expect(rangeStyle(number).paddingLeft==="31px"&&rangeStyle(number).borderRadius==="21px","real native text focus maps to SpinBox");
  expect(rangeStyle(rangeLabel).paddingLeft==="33px"&&rangeStyle(root.firstElementChild).paddingLeft==="34px"&&rangeStyle(root.firstElementChild).borderRadius==="35px","focus relational and within state");
  rangeSlider.focus();
  expect(rangeStyle(rangeSlider).paddingLeft==="36px"&&rangeStyle(number).paddingLeft!=="31px","focus transfer to ordinary native browser input");
  rangeSlider.blur();
  expect(rangeStyle(root.firstElementChild).paddingLeft!=="34px","blur clears inclusive focus");
  adapter.apply(0,"reset","",0);
  make(300,0); make(301,0,300,0); make(302,3,301,0); make(303,2,301,1);
  make(304,0,301,2); make(305,3,304,0); make(306,3,300,1);
  adapter.apply(302,"id","nested-button",0);adapter.apply(303,"id","nested-label",0);
  adapter.apply(301,"boundary","",1);adapter.apply(304,"boundary","",1);
  adapter.apply(301,"scopeInline",'#unmatched, :scope { > Button {color:blue} Button[disabled] {margin:19px} } :scope > Button {color:red} Button#nested-button {padding:2px; & {padding:4px} padding:8px;} Label::before {content:"X"} Label#nested-label, Label#nested-label::before {color:red; & {color:green}}',0);
  adapter.apply(301,"finishScope","",0);
  const nestedButton=root.querySelector("#nested-button"),nestedLabel=root.querySelector("#nested-label");
  expect(getComputedStyle(nestedButton).color==="rgb(0, 0, 255)","nested selector-list maximum specificity");
  expect(getComputedStyle(nestedButton).paddingLeft==="8px","nested interleaved declarations");
  expect(getComputedStyle(nestedLabel).color==="rgb(0, 128, 0)"&&getComputedStyle(nestedLabel,"::before").color==="rgb(255, 0, 0)","nested reference excludes pseudo-elements");
  expect(getComputedStyle(root.firstElementChild.lastElementChild).color!=="rgb(0, 0, 255)","nested scope excludes outside control");
  const innerBoundary=nestedLabel.nextElementSibling;
  expect(getComputedStyle(innerBoundary.firstElementChild).color!=="rgb(0, 0, 255)","nested scope respects descendant boundary");
  adapter.apply(302,"enabled","",0);
  expect(getComputedStyle(nestedButton).marginLeft==="19px","nested projected attributes");
  adapter.apply(0,"reset","",0);
  make(500,0);make(501,0,500,0);make(502,2,501,0);
  adapter.apply(500,"css","width:200px;height:160px;padding:10px",0);
  adapter.apply(501,"css","inline-size:50%;block-size:50%;padding:0px;direction:rtl",0);
  adapter.apply(502,"css","width:50%;height:50%;padding:0px",0);
  const percentParent=root.firstElementChild,percentChild=percentParent.firstElementChild,nestedPercent=percentChild.firstElementChild;
  const close=(a,b)=>Math.abs(a-b)<.1;
  expect(close(percentChild.getBoundingClientRect().width,90)&&close(percentChild.getBoundingClientRect().height,70),"percentage dimensions use actual parent content box");
  expect(close(nestedPercent.getBoundingClientRect().width,45)&&close(nestedPercent.getBoundingClientRect().height,35),"nested percentage dimensions");
  adapter.apply(500,"css","width:300px;height:200px;padding:10px",0);
  expect(close(percentChild.getBoundingClientRect().width,140)&&close(percentChild.getBoundingClientRect().height,90),"percentage layout responds to parent resize");
  adapter.apply(501,"css","width:25%;min-width:40%;height:100px;max-height:50%",0);
  expect(close(percentChild.getBoundingClientRect().width,112)&&close(percentChild.getBoundingClientRect().height,90),"percentage min/max constrain preferred dimensions");
  adapter.apply(500,"css","width:200px;height:160px;padding:10px;gap:10%",0);
  adapter.apply(501,"css","width:50%;height:80px;padding:10%;margin:5%",0);
  make(503,0,500,1);adapter.apply(503,"css","width:50%;height:20px;margin:0px",0);
  const gapSecond=percentParent.lastElementChild;
  expect(getComputedStyle(percentChild).paddingTop==="18px"&&getComputedStyle(percentChild).marginTop==="9px","vertical percentage edges use containing inline width");
  expect(close(gapSecond.getBoundingClientRect().top-percentChild.getBoundingClientRect().bottom,23),"vertical percentage gap uses container content height");
  adapter.apply(500,"css","width:300px;height:200px;padding:10px;gap:10%",0);
  expect(getComputedStyle(percentChild).paddingTop==="28px"&&getComputedStyle(percentChild).marginTop==="14px","percentage edges follow parent resize");
  expect(close(gapSecond.getBoundingClientRect().top-percentChild.getBoundingClientRect().bottom,32),"percentage gap follows new content height");
  adapter.apply(501,"css","width:50%;height:80px;border-radius:25% 10px / 10% 20px;direction:rtl;border-start-start-radius:20% 5px",0);
  expect(getComputedStyle(percentChild).borderTopLeftRadius==="25% 10%","elliptical corner axes survive CSS projection");
  expect(getComputedStyle(percentChild).borderTopRightRadius==="20% 5px","logical corner resolves under RTL");
  adapter.apply(501,"css","width:25vw;height:10vh;padding:1vmin;border-radius:1vmax;direction:rtl",0);
  const win=getComputedStyle(percentChild);
  expect(close(parseFloat(win.width),innerWidth*.25)&&close(parseFloat(win.height),innerHeight*.1),"viewport lengths use window axes, not parent");
  expect(close(parseFloat(win.paddingTop),Math.min(innerWidth,innerHeight)*.01)&&close(parseFloat(win.borderTopLeftRadius),Math.max(innerWidth,innerHeight)*.01),"viewport extrema");
  adapter.apply(501,"css","inline-size:25vi;block-size:10vb;direction:rtl",0);
  expect(close(parseFloat(getComputedStyle(percentChild).width),innerWidth*.25)&&close(parseFloat(getComputedStyle(percentChild).height),innerHeight*.1),"viewport logical axes in RTL");
  adapter.apply(501,"css","width:25dvw;height:10svh;padding:1lvmin;border-radius:1dvmax",0);
  const variants=getComputedStyle(percentChild);
  expect(close(parseFloat(variants.width),innerWidth*.25)&&close(parseFloat(variants.height),innerHeight*.1),"fixed desktop viewport variants");
  expect(close(parseFloat(variants.paddingTop),Math.min(innerWidth,innerHeight)*.01)&&close(parseFloat(variants.borderTopLeftRadius),Math.max(innerWidth,innerHeight)*.01),"small large dynamic desktop axes");
  adapter.apply(501,"css","--env-fallback:9px;padding-left:env(safe-area-inset-left,99px);padding-top:env(lb-unknown,var(--env-fallback));direction:rtl",0);
  const environment=getComputedStyle(percentChild);
  expect(environment.paddingLeft==="0px"&&environment.paddingTop==="9px","browser resolves known zero and nested environment fallback in physical axes");
  adapter.apply(501,"css","font-family:monospace;font-size:20px;width:10ch;height:2rch;padding:1ex 1cap 1ic 1rex;margin-left:1ric",0);
  const metrics=getComputedStyle(percentChild);
  const narrowWidth=parseFloat(metrics.width),rootHeight=parseFloat(metrics.height);
  expect(narrowWidth>0&&rootHeight>0&&parseFloat(metrics.paddingTop)>0&&parseFloat(metrics.paddingRight)>0&&parseFloat(metrics.paddingBottom)>0&&parseFloat(metrics.marginLeft)>0,"browser uses font metric units");
  adapter.apply(501,"css","font-family:monospace;font-size:40px;width:10ch;height:2rch",0);
  expect(close(parseFloat(getComputedStyle(percentChild).width),narrowWidth*2)&&close(parseFloat(getComputedStyle(percentChild).height),rootHeight),"font metric lengths respond to local font without changing root");
  adapter.apply(500,"css","font-size:20px;line-height:1.5;width:300px;height:200px",0);
  adapter.apply(501,"css","font-size:30px;width:2lh;height:1rlh",0);
  expect(getComputedStyle(percentChild).width==="90px"&&getComputedStyle(percentChild).lineHeight==="45px","unitless line-height inherits as factor");
  adapter.apply(500,"css","font-size:20px;line-height:125%;width:300px;height:200px",0);
  expect(getComputedStyle(percentChild).width==="50px"&&getComputedStyle(percentChild).lineHeight==="25px","percentage line-height inherits as computed length");
  make(504,39,500,2);adapter.apply(504,"id","mixed-line-host",0);
  adapter.apply(504,"richBegin","",0);
  adapter.apply(504,"richOpen","span",0);
  adapter.apply(504,"richAttr","style\\nfont-size:30px;line-height:2",0);
  adapter.apply(504,"richOpen","span",0);
  adapter.apply(504,"richAttr","style\\nfont-size:1lh",0);
  adapter.apply(504,"richText","Line metrics",0);
  adapter.apply(504,"richClose","",0);adapter.apply(504,"richClose","",0);
  adapter.apply(504,"richCommit","",0);
  const mixedLine=root.querySelector("#mixed-line-host span span");
  expect(getComputedStyle(mixedLine).fontSize==="60px"&&getComputedStyle(mixedLine).lineHeight==="120px","inline line height factor and parent lh");
  document.getElementById("result").textContent="SEMANTIC_DOM_PASSED";
</script></body></html>`;
  const path = join(workspace, "test.html");
  writeFileSync(path, html);
  const result = spawnSync(browser, ["--headless=new","--disable-gpu",
    "--no-first-run","--disable-background-networking","--user-data-dir="+join(workspace,"profile"),
    "--dump-dom",pathToFileURL(path).href], {encoding:"utf8",timeout:30000,maxBuffer:2**20});
  assert.equal(result.status, 0, result.stderr);
  assert.match(result.stdout, /<output id="result">SEMANTIC_DOM_PASSED<\/output>/);
  console.log("Semantic elements, document/scoped styles, direction, theme and CSS precedence passed");
} finally {
  rmSync(workspace,{recursive:true,force:true});
}
