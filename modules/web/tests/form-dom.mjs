// Exercise the real DOM adapter independently from the WASM compiler.
import {spawnSync} from "node:child_process";
import {mkdtempSync, readFileSync, writeFileSync, rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {pathToFileURL} from "node:url";
import assert from "node:assert/strict";

const browser = process.argv[2] || "chromium";
const workspace = mkdtempSync(join(tmpdir(), "ladybyte-forms-"));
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
  function make(id,kind,parent=0,index=0) {
    adapter.apply(id,"create","",kind);
    adapter.apply(id,"place",String(parent),index);
  }
  const activations = [];
  adapter.attach({_lb_event:(...args)=> {
    activations.push(args);
    if (args[1]===14) adapter.apply(104,"formFocus","",0);
  },_lb_flush:()=>{},_lb_viewport:()=>{}});
  make(101,51); // form
  make(102,52,101,0); // fieldset
  make(103,53,102,0); adapter.apply(103,"text","Account",0);
  make(104,8,102,1); adapter.apply(104,"id","username",0); adapter.apply(104,"formName","username",0);
  make(105,2,102,2); adapter.apply(105,"labelFor","username",0);
  make(106,54,102,3); adapter.apply(106,"text","Output",0);
  make(107,55,101,1); adapter.apply(107,"min","",2); adapter.apply(107,"max","",10); adapter.apply(107,"value","",4);
  make(108,3,101,2); adapter.apply(108,"buttonRole","",1);
  make(109,3,101,3); adapter.apply(109,"buttonRole","",2);
  const form = root.querySelector("form"), label = form.querySelector("label");
  const input = form.querySelector("input"), fieldset = form.querySelector("fieldset");
  expect(fieldset.firstElementChild.localName==="legend", "fieldset legend");
  expect(form.querySelector("output").value==="Output", "output DOM value");
  expect(label.control===input && input.name==="username", "HTML association and name");
  label.click();
  expect(document.activeElement===input && JSON.stringify(activations)==="[[105,14,0]]", "label focus exactly once");
  form.querySelector("button[type=submit]").click();
  form.querySelector("button[type=reset]").click();
  form.requestSubmit(); form.reset();
  expect(JSON.stringify(activations)==="[[105,14,0],[108,0,0],[109,0,0],[101,15,0],[101,16,0]]","prevent native submit/reset and single dispatch");
  const meter = form.querySelector("meter");
  expect(meter.min===2 && meter.max===10 && meter.value===4, "bounded scalar DOM meter");
  make(112,9,102,4);make(113,15,102,5);
  const area=fieldset.querySelector("textarea"),spin=fieldset.querySelector("[data-lb=SpinBox]");
  adapter.apply(102,"boundary","",1);
  adapter.apply(102,"scopeInline","TextInput:required {padding:7px} TextInput:optional {padding:9px} TextInput:read-write {border-radius:11px} TextInput:read-only {border-radius:13px} TextInput[readonly] {margin:19px} TextInput:placeholder-shown + Label {padding:23px} :scope:has(> TextInput:required) {padding:17px} SpinBox:read-write {padding:15px} Label:read-only {color:#123456} Label:optional {color:red} TextArea:optional {border-radius:29px}",0);
  adapter.apply(102,"finishScope","",0);
  const style=node=>getComputedStyle(node);
  expect(style(input).paddingLeft==="9px"&&style(input).borderRadius==="11px","optional editable field");
  expect(style(spin).paddingLeft==="15px"&&style(area).borderRadius==="29px","numeric writable and optional multiline");
  expect(style(label).color==="rgb(18, 52, 86)","noneditable label is read-only, not optional");
  adapter.apply(104,"placeholder","Username",0);
  expect(style(label).paddingLeft==="23px","visible placeholder changes sibling");
  adapter.apply(104,"required","",1);
  expect(style(input).paddingLeft==="7px"&&style(fieldset).paddingLeft==="17px","required state and relational invalidation");
  adapter.apply(104,"textValue","Alice",0);
  expect(style(label).paddingLeft!=="23px","nonempty value hides placeholder");
  adapter.apply(104,"readOnly","",1);
  expect(style(input).borderRadius==="13px"&&style(input).marginLeft==="19px","authored readonly");
  adapter.apply(104,"readOnly","",0);
  expect(style(input).borderRadius==="11px","restored editable state");
  adapter.apply(102,"enabled","",0);
  expect(style(input).borderRadius==="13px"&&style(spin).paddingLeft!=="15px"&&style(input).paddingLeft==="7px","inherited disablement does not change requiredness");
  expect(style(input).marginLeft!=="19px","effective disabled is not authored readonly");
  adapter.apply(102,"enabled","",1);
  adapter.apply(104,"textValue","",0);
  expect(style(label).paddingLeft==="23px","restored empty value restores placeholder");
  adapter.apply(104,"placeholder","",0);
  expect(style(label).paddingLeft!=="23px","empty hint does not match");
  adapter.apply(104,"required","",0);
  expect(style(input).paddingLeft==="9px"&&style(fieldset).paddingLeft!=="17px","required removal restores optional");
  adapter.apply(104,"inputKind","date",0); adapter.apply(104,"placeholder","Choose date",0);
  expect(style(label).paddingLeft!=="23px","browser temporal picker does not display text hint");
  adapter.apply(104,"inputKind","text",0);
  expect(style(label).paddingLeft==="23px","text input kind restores hint");
  adapter.apply(102,"scopeInline","TextInput:valid {padding:31px} TextInput:invalid {padding:32px} TextInput:invalid + Label {padding:33px} :scope:has(> TextInput:invalid) {padding:34px} Label:valid, Label:invalid {color:red} :scope:valid {border-radius:21px} :scope:invalid {border-radius:22px} TextInput:user-valid {border-radius:41px} TextInput:user-invalid {border-radius:42px}",0);
  adapter.apply(102,"finishScope","",0);
  adapter.apply(104,"validationState","",2);
  expect(style(input).paddingLeft==="31px"&&style(fieldset).borderRadius==="21px","shared valid snapshot");
  expect(style(input).borderRadius!=="41px","valid before interaction");
  adapter.apply(104,"validationInteracted","",1);
  expect(style(input).borderRadius==="41px","user valid projection");
  adapter.apply(104,"validationState","",3);
  expect(style(input).borderRadius==="42px","user invalid projection");
  adapter.apply(104,"validationInteracted","",0);
  expect(style(input).borderRadius!=="42px","reset interaction hides user error");
  expect(style(input).paddingLeft==="32px"&&style(label).paddingLeft==="33px"&&style(fieldset).paddingLeft==="34px"&&style(fieldset).borderRadius==="22px"&&form.dataset.lbValidation==="invalid","invalid snapshot and aggregate refresh");
  expect(style(label).color!=="rgb(255, 0, 0)","nonvalidatable label");
  adapter.apply(104,"readOnly","",1);
  expect(style(input).paddingLeft!=="32px"&&style(input).paddingLeft!=="31px"&&form.dataset.lbValidation==="valid","readonly excluded from validity");
  adapter.apply(104,"readOnly","",0);
  adapter.apply(102,"enabled","",0);
  expect(style(input).paddingLeft!=="32px"&&style(input).paddingLeft!=="31px"&&form.dataset.lbValidation==="valid","disabled excluded from validity");
  adapter.apply(102,"enabled","",1);
  adapter.apply(104,"validationState","",1);
  expect(style(input).paddingLeft!=="32px"&&style(input).paddingLeft!=="31px"&&form.dataset.lbValidation==="unknown","unevaluated custom validator is neither");
  adapter.apply(104,"validationState","",3);
  adapter.apply(104,"place","101",4);
  expect(fieldset.dataset.lbValidation==="valid"&&form.dataset.lbValidation==="invalid","reparent updates both aggregates");
  adapter.apply(104,"place","102",1);
  expect(fieldset.dataset.lbValidation==="invalid","reparent restores fieldset validity");
  adapter.apply(102,"enabled","",0); label.click();
  expect(activations.length===5 && input.matches(":disabled"), "disabled fieldset");
  let rejected=false;
  try { make(110,51,102,4); } catch { rejected=true; }
  expect(rejected && !fieldset.querySelector("form"),"nested form");
  rejected=false;
  try { make(111,53,102,4); } catch { rejected=true; }
  expect(rejected,"late legend");
  make(201,51);make(202,0,201,0);make(203,3,202,0);make(204,3,201,1);
  adapter.apply(203,"buttonRole","",1);adapter.apply(204,"buttonRole","",1);
  adapter.apply(201,"boundary","",1);
  adapter.apply(201,"scopeInline","Button:default {padding:17px} RadioButton:indeterminate {padding:19px} CheckBox:indeterminate {padding:21px} CheckBox[checked]:indeterminate {padding:29px} CheckBox:checked:indeterminate {padding:99px} ProgressBar:indeterminate {padding:25px} Meter:indeterminate {padding:99px} CheckBox:default {border-radius:17px} RadioButton:default {border-radius:19px}",0);
  adapter.apply(201,"finishScope","",0);
  const choiceForm=[...root.querySelectorAll("form")].find(f=>f.querySelector("[data-lb-default]")&&f!==form);
  let [first,second]=choiceForm.querySelectorAll("button");
  expect(getComputedStyle(first).paddingLeft==="17px"&&getComputedStyle(second).paddingLeft!=="17px","default authored first submit");
  adapter.apply(204,"place","201",0);
  expect(getComputedStyle(second).paddingLeft==="17px"&&getComputedStyle(first).paddingLeft!=="17px","default after keyed reorder");
  adapter.apply(204,"buttonRole","",0);
  expect(getComputedStyle(first).paddingLeft==="17px","default role change");
  make(205,0,201,2);make(206,11,205,0);make(207,11,205,1);make(208,11,205,2);
  adapter.apply(206,"radioGroup","one",0);adapter.apply(207,"radioGroup","one",0);adapter.apply(208,"radioGroup","two",0);
  let [r1,r2,r3]=choiceForm.querySelectorAll("[data-lb=RadioButton]");
  expect([r1,r2,r3].every(r=>getComputedStyle(r).paddingLeft==="19px"),"unchecked direct radio groups");
  make(209,10,205,3);
  const mixed=choiceForm.querySelector("[data-lb=CheckBox]");
  adapter.apply(209,"indeterminate","",1);
  expect(mixed.getAttribute("aria-checked")==="mixed"&&getComputedStyle(mixed).paddingLeft==="21px","mixed unchecked");
  adapter.apply(209,"checked","",1);
  expect(mixed.getAttribute("aria-checked")==="mixed"&&getComputedStyle(mixed).paddingLeft==="29px","mixed plus checked");
  adapter.apply(209,"indeterminate","",0);
  expect(mixed.getAttribute("aria-checked")==="true"&&getComputedStyle(mixed).paddingLeft!=="29px","clear mixed");
  adapter.apply(206,"checked","",1);
  expect(getComputedStyle(r1).paddingLeft!=="19px"&&getComputedStyle(r2).paddingLeft!=="19px"&&getComputedStyle(r3).paddingLeft==="19px","radio group isolation");
  adapter.apply(206,"radioGroup","two",0);
  expect(getComputedStyle(r2).paddingLeft==="19px"&&getComputedStyle(r3).paddingLeft!=="19px","regroup checked radio");
  adapter.apply(209,"defaultChecked","",1);
  expect(mixed.hasAttribute("data-lb-default")&&getComputedStyle(mixed).borderTopLeftRadius==="17px","authored checkbox default");
  adapter.apply(209,"checked","",0);
  expect(mixed.getAttribute("aria-checked")==="false"&&getComputedStyle(mixed).borderTopLeftRadius==="17px","checkbox default survives unchecked");
  adapter.apply(209,"indeterminate","",1);
  expect(getComputedStyle(mixed).borderTopLeftRadius==="17px","default and mixed coexist");
  adapter.apply(209,"defaultChecked","",0);
  expect(!mixed.hasAttribute("data-lb-default")&&getComputedStyle(mixed).borderTopLeftRadius!=="17px","clear default only");
  adapter.apply(207,"defaultChecked","",1);
  expect(getComputedStyle(r2).borderTopLeftRadius==="19px"&&r2.getAttribute("aria-checked")==="false","radio default independent of selection");
  adapter.apply(207,"checked","",1);
  adapter.apply(207,"checked","",0);
  expect(getComputedStyle(r2).borderTopLeftRadius==="19px","radio default survives live changes");
  make(210,6,205,4);
  const progress=choiceForm.querySelector("progress");
  expect(progress.hasAttribute("value")&&progress.position===0,"fresh progress determinate zero");
  adapter.apply(210,"max","",100);adapter.apply(210,"indeterminate","",1);
  expect(!progress.hasAttribute("value")&&progress.position===-1&&getComputedStyle(progress).paddingLeft==="25px","explicit unknown and CSS");
  adapter.apply(210,"value","",30);adapter.apply(210,"max","",60);
  expect(!progress.hasAttribute("value")&&progress.position===-1,"unknown survives range/value update");
  adapter.apply(210,"indeterminate","",0);
  expect(progress.position===0.5&&getComputedStyle(progress).paddingLeft!=="25px","restore retained value");
  adapter.apply(210,"indeterminate","",1);adapter.apply(210,"value","",0);adapter.apply(210,"indeterminate","",0);
  expect(progress.hasAttribute("value")&&progress.position===0,"restore explicit minimum");
  make(212,2,205,5);adapter.apply(212,"id","generated",0);adapter.apply(212,"text","Authored",0);
  adapter.apply(205,"boundary","",1);
  adapter.apply(205,"scopeInline",'Label#generated::before {content:"["; color:green} Label#generated::after {content:"]"} Label#generated.active::after {content:"!"}',0);
  adapter.apply(205,"finishScope","",0);
  const generated=choiceForm.querySelector("#generated");
  expect(generated.textContent==="Authored"&&generated.childElementCount===0,"generated text not an authored child");
  expect(getComputedStyle(generated,"::before").content==='"["'&&getComputedStyle(generated,"::before").color==="rgb(0, 128, 0)","real scoped before");
  expect(getComputedStyle(generated,"::after").content==='"]"',"real scoped after");
  adapter.apply(212,"classes","active",0);
  expect(getComputedStyle(generated,"::after").content==='"!"',"retained class changes generated content");
  make(213,0,205,6);adapter.apply(213,"id","generated-box",0);
  adapter.apply(213,"css","gap:4px",0);
  make(214,2,213,0);adapter.apply(214,"text","Only child",0);
  adapter.apply(213,"boundary","",1);
  adapter.apply(213,"scopeInline",'Panel::before {content:"";padding:6px;background-color:#123456} Panel::after {content:"Footer";padding:3px;background-color:#005500} Panel > Label:only-child {border-radius:19px} Panel.active::before {content:"Header"}',0);
  adapter.apply(213,"finishScope","",0);
  const stack=choiceForm.querySelector("#generated-box"),child=stack.querySelector("label");
  expect(stack.childElementCount===1&&child.textContent==="Only child","generated boxes are not authored children");
  expect(getComputedStyle(stack,"::before").content==='""'&&getComputedStyle(stack,"::before").paddingTop==="6px","real empty generated box with padding");
  expect(getComputedStyle(child).borderTopLeftRadius==="19px","structural selectors ignore generated boxes");
  const oldY=child.getBoundingClientRect().top-stack.getBoundingClientRect().top;
  expect(oldY>=16,"empty pseudo box consumes flow space");
  adapter.apply(213,"classes","active",0);
  expect(child.getBoundingClientRect().top-stack.getBoundingClientRect().top>oldY,"header text grows box");
  document.getElementById("result").textContent="FORM_DOM_PASSED";
</script></body></html>`;
  const path = join(workspace, "test.html");
  writeFileSync(path, html);
  const result = spawnSync(browser, ["--headless=new","--disable-gpu",
    "--no-first-run","--disable-background-networking","--user-data-dir="+join(workspace,"profile"),
    "--dump-dom",pathToFileURL(path).href], {encoding:"utf8",timeout:30000,maxBuffer:2**20});
  assert.equal(result.status, 0, result.stderr);
  assert.match(result.stdout, /<output id="result">FORM_DOM_PASSED<\/output>/);
  console.log("Form tags, associated labels, disabled groups and submission routing passed");
} finally {
  rmSync(workspace,{recursive:true,force:true});
}
