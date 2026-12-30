"use strict";

let instance = 0;
let documentHeadOwner = null;
let documentWindowOwner = null;
function bridge(root, status, bundle) {
  const prefix = "m" + (++instance) + "-";
  root.setAttribute("data-lb-theme-host", "");
  const elements = new Map([[0, root]]);
  const directionRoot = root.id === "app" ? document.documentElement : root;
  const originalDirection = directionRoot.getAttribute("dir");
  const originalLanguage = directionRoot.getAttribute("lang");
  let contextLanguage;
  let contextDirection=originalDirection==="rtl"?"rtl":"ltr";
  let directionSelectors=false;
  function refreshDocumentLanguage() {
    const value = documentWindow?.hasAttribute("lang") ? documentWindow.getAttribute("lang") : contextLanguage;
    if(value===undefined)return; // preserve the host when no language was supplied
    if(value===null)directionRoot.removeAttribute("lang");
    else directionRoot.setAttribute("lang",value);
  }
  const styles = new Map();
  const ownedComponentScopes=new Map();
  let nextStyleToken=0;
  const richPending = new Map(), richMounted = new WeakSet();
  const inlineTags = new Set("strong em b i code kbd samp small sub sup span br abbr bdi bdo cite data dfn mark q s time u var ins del wbr ruby rt rp a".split(" "));
  const inlineOwners = new Set(["Label","H1","H2","H3","H4","H5","H6","P","Pre","Blockquote"]);
  function richStack(el) {
    const stack = richPending.get(el);
    if (!stack) throw Error("No inline text transaction");
    return stack;
  }
  function validateRuby(node) {
    let base = false, annotated = false, openingRp = false, closingRp = false, justAnnotated = false;
    for (const child of node.childNodes) {
      if (child.localName === "rt") {
        if (!base) throw Error("Rt requires a preceding ruby base");
        annotated = justAnnotated = true;
        base = openingRp = closingRp = false;
      } else if (child.localName === "rp") {
        if (base && !openingRp) openingRp = true;
        else if (justAnnotated && !closingRp) closingRp = true;
        else throw Error("Rp must delimit an Rt annotation");
      } else {
        const whitespace = !child.textContent.trim();
        if (whitespace && (openingRp || justAnnotated)) continue;
        if (openingRp) throw Error("Rp must precede an Rt annotation");
        if (!whitespace) base = true;
        justAnnotated = false;
      }
    }
    if (openingRp || !annotated) throw Error("Ruby requires an Rt annotation");
  }
  function safeInlineHref(href) {
    if (!href || href.startsWith("//")) return false;
    for (const char of href) {
      const c = char.codePointAt(0);
      if (c <= 0x20 || c === 0x7f || c === 0x5c) return false;
    }
    const colon = href.indexOf(":");
    const boundary = href.search(/[/?#]/);
    if (colon < 0 || (boundary >= 0 && colon > boundary)) return true;
    const scheme = href.slice(0,colon).toLowerCase();
    const rest = href.slice(colon+1);
    if (scheme === "mailto") return !!rest && !rest.startsWith("//");
    if (scheme !== "http" && scheme !== "https") return false;
    if (!rest.startsWith("//")) return false;
    const authority = rest.slice(2).split(/[/?#]/,1)[0];
    return !!authority && !authority.includes("@");
  }
  function richAttribute(node, name, value) {
    const tag = node.localName;
    const valid = ["class","id","style","lang"].includes(name) || (tag === "a" && name === "href" && safeInlineHref(value)) ||
      (tag === "abbr" && name === "title") ||
      (tag === "data" && name === "value") ||
      (["time","ins","del"].includes(tag) && name === "datetime") ||
      (["q","ins","del"].includes(tag) && name === "cite") ||
      (["bdi","bdo"].includes(tag) && name === "dir" &&
        (value === "rtl" || value === "ltr" || (tag === "bdi" && value === "auto")));
    if (!valid || node.hasAttribute(name)) throw Error("Invalid inline attribute");
    if (name === "style") validateRichCss(value);
    node.setAttribute(name, value);
    if(name==="lang")node.setAttribute("data-lb-a-lang",value);
  }

  const names = ["Panel", "Toolbar", "Label", "Button", "Image", "Slider", "ProgressBar", "Element", "TextInput", "TextArea", "CheckBox", "RadioButton", "Switch", "ComboBox", "Select", "SpinBox", "Separator", "Div", "Span", "Address", "Article", "Aside", "Footer", "Header", "Hgroup", "Main", "Nav", "Section", "Search", "Figure", "Figcaption", "Window", "Body", "H1", "H2", "H3", "H4", "H5", "H6", "P", "Pre", "Blockquote", "Br", "Hr", "Ul", "Ol", "Li", "ListMenu", "Dl", "Dt", "Dd", "Form", "Fieldset", "Legend", "Output", "Meter"];
  const tags = ["div", "div", "label", "button", "img", "input", "progress", "div", "input", "textarea", "button", "button", "button", "select", "select", "div", "div", "div", "span", "address", "article", "aside", "footer", "header", "hgroup", "main", "nav", "section", "search", "figure", "figcaption", "html", "body", "h1", "h2", "h3", "h4", "h5", "h6", "p", "pre", "blockquote", "br", "hr", "ul", "ol", "li", "menu", "dl", "dt", "dd", "form", "fieldset", "legend", "output", "meter"];
  names[78] = "FileInput"; tags[78] = "input";
  names[79] = "Canvas"; tags[79] = "canvas";
  names[80] = "Picture"; tags[80] = "picture";
  names[61] = "ColorPicker"; tags[61] = "input";
  names[62] = "DatePicker"; tags[62] = "input";
  names[63] = "Table"; tags[63] = "table";
  names[64] = "Caption"; tags[64] = "caption";
  names[65] = "Colgroup"; tags[65] = "colgroup";
  names[66] = "Col"; tags[66] = "col";
  names[67] = "Thead"; tags[67] = "thead";
  names[68] = "Tbody"; tags[68] = "tbody";
  names[69] = "Tfoot"; tags[69] = "tfoot";
  names[70] = "Tr"; tags[70] = "tr";
  names[71] = "Th"; tags[71] = "th";
  names[72] = "Td"; tags[72] = "td";
  names[73] = "Details"; tags[73] = "details";
  names[74] = "Summary"; tags[74] = "summary";
  names[75]="Portal";tags[75]="div";
  names[76]="Popup";tags[76]="div";
  names[77]="Dialog";tags[77]="dialog";
  // The actual html/body belong to the browser. Logical document widgets
  // are detached proxies; their attributes project onto the real elements.
  // Body's visual descendants stay inside the safe-area host.
  let documentWindow = null, documentBody = null;
  const projected = new Map();
  const bodyChildren = new Set();
  const authoredChildren=new Map(), authoredParent=new Map(), authoredText=new Set();
  // The installed Chromium/browser may support only Selectors 3 :lang.
  // Cache the language ranges actually mentioned by active stylesheets,
  // then annotate authored nodes using the same extended filter as native.
  const languageRanges=new Map();
  function matchesLanguage(tag,range) {
    if(!tag||!range)return !tag&&!range;
    const valid=s=>s==="*"||/^[a-z0-9]+$/i.test(s);
    const actual=tag.toLowerCase().split("-"), wanted=range.toLowerCase().split("-");
    if(actual.includes("*")||!actual.every(valid)||!wanted.every(valid)||
       (wanted[0]!=="*"&&wanted[0]!==actual[0]))return false;
    let i=1,j=1;
    while(i<wanted.length) {
      if(wanted[i]==="*"){++i;continue;}
      if(j===actual.length)return false;
      if(wanted[i]===actual[j]){++i;++j;continue;}
      if(actual[j].length===1)return false;
      ++j;
    }
    return true;
  }
  function contentLanguage(node) {
    for(let current=node;current;) {
      if(current.hasAttribute("lang"))return current.getAttribute("lang");
      // Portals and the document Body's visual children may be physically
      // reparented. Language inherits along the authored C++ tree.
      current=authoredParent.get(current)||current.parentElement;
    }
    return contextLanguage??directionRoot.getAttribute("lang")??"";
  }
  function refreshLanguageMatches(changed=null) {
    if(!languageRanges.size)return;
    const nodes=new Set();
    function collect(node) {
      if(!node||nodes.has(node))return;
      nodes.add(node);
      for(const child of authoredChildren.get(node)||[])collect(child);
      if(richMounted.has(node))
        for(const child of node.querySelectorAll("[data-lb-inline]"))nodes.add(child);
    }
    if(changed)collect(changed);
    else {
      for(const node of [directionRoot,root,...elements.values()])collect(node);
      if(directionRoot===document.documentElement)collect(document.body);
    }
    for(const node of nodes) {
      const tag=contentLanguage(node);
      const matching=[...languageRanges].filter(([,range])=>matchesLanguage(tag,range)).map(([token])=>token).join(" ");
      if(matching)node.setAttribute("data-lb-lang-match",matching);
      else node.removeAttribute("data-lb-lang-match");
    }
    if(documentWindow&&nodes.has(documentWindow))projectAttributes(documentWindow,document.documentElement);
    if(documentBody&&nodes.has(documentBody))projectAttributes(documentBody,document.body);
    refreshDocumentLanguage();
  }
  function registerLanguageRanges(css) {
    if(!directionSelectors&&css.includes("[data-lb-semantic-dir=")) {
      directionSelectors=true;
      refreshSemanticDirection();
    }
    let added=false;
    for(const match of css.matchAll(/\[data-lb-lang-match\s*~=\s*["'](x(?:[a-f0-9]{2})*)["']\]/g)) {
      const token=match[1];
      if(languageRanges.has(token))continue;
      if(languageRanges.size>=1024)throw Error("Too many CSS language ranges");
      const bytes=Uint8Array.from(token.slice(1).match(/../g)||[],value=>parseInt(value,16));
      languageRanges.set(token,new TextDecoder().decode(bytes));added=true;
    }
    if(added)refreshLanguageMatches();
  }
  function projectLanguageRanges(raw) {
    // Split only top-level commas outside strings and CSS escapes/comments.
    const ranges=[];let text="",quote="";
    const flush=()=>{ranges.push(text.trim());text="";};
    for(let i=0;i<raw.length;++i) {
      const c=raw[i];
      if(c==="\\") {
        const escape=raw.slice(i).match(/^\\(?:[0-9a-f]{1,6}\s?|[^\r\n\f])/i);
        if(!escape)throw Error("Invalid CSS language escape");
        text+=escape[0];i+=escape[0].length-1;continue;
      }
      if(quote) {text+=c;if(c===quote)quote="";continue;}
      if(c==="'"||c==='"'){quote=c;text+=c;continue;}
      if(raw.startsWith("/*",i)) {
        const end=raw.indexOf("*/",i+2);
        if(end<0)throw Error("Unterminated CSS language comment");
        text+=" ";i=end+1;continue;
      }
      if(c===",")flush();else text+=c;
    }
    if(quote)throw Error("Unterminated CSS language string");
    flush();
    function decode(value) {
      const string=value.match(/^(?:"(?:[^"\\]|\\.)*"|'(?:[^'\\]|\\.)*')$/s);
      if(string)value=value.slice(1,-1);
      else if(!/^[-_a-z\u0080-\uFFFF](?:[-_a-z0-9\u0080-\uFFFF]|\\(?:[0-9a-f]{1,6}\s?|[^\r\n\f]))*$/i.test(value)&&!value.startsWith("\\"))
        throw Error("Invalid CSS language range");
      return value.replace(/\\(?:([0-9a-f]{1,6})\s?|([^\r\n\f]))/gi,(_,hex,char)=>{
        const code=hex?parseInt(hex,16):0;
        return hex?(code>0&&code<=0x10ffff?String.fromCodePoint(code):"\uFFFD"):char;
      }).toLowerCase();
    }
    const arms=ranges.map(range=>{
      const token="x"+Array.from(new TextEncoder().encode(decode(range)),b=>b.toString(16).padStart(2,"0")).join("");
      return '[data-lb-lang-match~="'+token+'"]';
    });
    return arms.length===1?arms[0]:":is("+arms.join(", ")+")";
  }

  function updateEmpty(node) {
    if(!node?.hasAttribute("data-lb"))return;
    node.toggleAttribute("data-lb-empty",!authoredChildren.get(node)?.size&&!authoredText.has(node));
    if(node===documentWindow){projectAttributes(node,document.documentElement);refreshDocumentLanguage();}
    if(node===documentBody)projectAttributes(node,document.body);
  }
  function isValidationContainer(node) {
    return node?.dataset.lb==="Form"||node?.dataset.lb==="Fieldset";
  }
  function updateFormValidity(node) {
    function visit(current) {
      if(current.hasAttribute("data-lb-a-disabled"))return "valid";
      if(editors.has(current))return current.hasAttribute("data-lb-a-readonly")
        ? "valid" : (current.dataset.lbValidation||"valid");
      let result="valid";
      for(const child of authoredChildren.get(current)||[]) {
        const value=visit(child);
        if(value==="invalid")return value;
        if(value==="unknown")result=value;
      }
      return result;
    }
    for(let ancestor=authoredParent.get(node);ancestor;ancestor=authoredParent.get(ancestor)) {
      if(ancestor.hasAttribute("data-lb-a-disabled")) {
        node.dataset.lbValidation="valid";
        return;
      }
    }
    node.dataset.lbValidation=visit(node);
  }
  function refreshValidityAncestors(node) {
    for(let current=node;current;current=authoredParent.get(current))
      if(isValidationContainer(current))updateFormValidity(current);
  }
  function refreshValiditySubtree(node) {
    if(isValidationContainer(node))updateFormValidity(node);
    // Native top-layer dialogs remain part of the authored tree.
    for(const child of authoredChildren.get(node)||[])refreshValiditySubtree(child);
  }
  const formDefaults=new WeakMap(), radioGroups=new WeakMap();
  function authoredForm(node) {
    for(let current=node;current;current=authoredParent.get(current))
      if(current.dataset.lb==="Form")return current;
    return null;
  }
  function refreshFormDefault(form) {
    if(!form)return;
    const pending=[...(authoredChildren.get(form)||[])].reverse();
    let next=null;
    while(pending.length) {
      const current=pending.pop();
      if(current.dataset.lb==="Form")continue;
      if(current.dataset.lb==="Button"&&current.type==="submit"){next=current;break;}
      for(const child of [...(authoredChildren.get(current)||[])].reverse())pending.push(child);
    }
    const previous=formDefaults.get(form);
    if(previous!==next) {
      previous?.removeAttribute("data-lb-default");
      if(next){next.setAttribute("data-lb-default","");formDefaults.set(form,next);}
      else formDefaults.delete(form);
    }
  }
  function refreshRadioPeers(parent,orphan=null) {
    const groups=new Map();
    for(const node of parent?(authoredChildren.get(parent)||[]):orphan?[orphan]:[]) {
      if(node.dataset.lb!=="RadioButton")continue;
      const name=radioGroups.get(node)||"";
      if(!groups.has(name))groups.set(name,{nodes:[],checked:false});
      const group=groups.get(name);
      group.nodes.push(node);group.checked||=node.hasAttribute("data-lb-a-checked");
    }
    for(const group of groups.values())
      for(const node of group.nodes)node.toggleAttribute("data-lb-indeterminate",!group.checked);
  }
  function containsSubmit(node) {
    const pending=[node];
    while(pending.length) {
      const current=pending.pop();
      if(current.dataset.lb==="Form")continue;
      if(current.dataset.lb==="Button"&&current.type==="submit")return true;
      for(const child of authoredChildren.get(current)||[])pending.push(child);
    }
    return false;
  }
  function trackPlacement(node,parent,index) {
    const former=authoredParent.get(node);
    const owner=parent?.hasAttribute("data-lb")?parent:undefined;
    const same=former===owner;
    if(same&&(index===undefined||!owner||[...(authoredChildren.get(owner)||[])][index]===node))return;
    const formerForm=authoredForm(node);
    if(former) {
      authoredChildren.get(former)?.delete(node);
      updateEmpty(former);
    }
    if(owner) {
      authoredParent.set(node,owner);
      const children=[...(authoredChildren.get(owner)||[])];
      // Retain authored order, including same-parent keyed reordering.
      children.splice(index===undefined?children.length:index,0,node);
      authoredChildren.set(owner,new Set(children));
      updateEmpty(owner);
    } else authoredParent.delete(node);
    refreshValidityAncestors(former);
    refreshValidityAncestors(owner);
    refreshValiditySubtree(node);
    const nextForm=authoredForm(node);
    if((formerForm||nextForm)&&containsSubmit(node)) {
      refreshFormDefault(formerForm);
      if(nextForm!==formerForm)refreshFormDefault(nextForm);
    }
    if(node.dataset.lb==="RadioButton") {
      refreshRadioPeers(former);
      refreshRadioPeers(owner,node);
    }
  }
  function trackText(node,nonempty) {
    if(nonempty)authoredText.add(node);else authoredText.delete(node);
    updateEmpty(node);
  }
  function structuralText(kind) {
    return ["Element","Panel","Toolbar","Label","Button","CheckBox","RadioButton","Switch","Summary",
      "H1","H2","H3","H4","H5","H6","P","Pre","Blockquote","Legend","Output",
      "Div","Span","Address","Article","Aside","Footer","Header","Hgroup","Main","Nav","Section","Search",
      "Figure","Figcaption","Ul","Ol","Li","ListMenu","Dl","Dt","Dd","Form","Fieldset","Table","Caption",
      "Colgroup","Col","Thead","Tbody","Tfoot","Tr","Th","Td","Details","Portal","Popup","Dialog"].includes(kind);
  }
  function restoreAttributes(proxy) {
    const record = projected.get(proxy);
    if (!record) return;
    for (const [name, value] of record.original) {
      if (value === null) record.target.removeAttribute(name);
      else record.target.setAttribute(name, value);
    }
    projected.delete(proxy);
  }
  function projectAttributes(proxy, target) {
    if (!projected.has(proxy)) projected.set(proxy, {target, original:new Map()});
    const record = projected.get(proxy);
    for (const [name, value] of record.original) {
      if (!proxy.hasAttribute(name)) {
        if (value === null) target.removeAttribute(name);
        else target.setAttribute(name, value);
      }
    }
    for (const {name, value} of proxy.attributes) {
      if (!record.original.has(name)) record.original.set(name, target.getAttribute(name));
      if (target.getAttribute(name) !== value) target.setAttribute(name, value);
    }
  }
  function clearDocumentBody() {
    if (!documentBody) return;
    for (const node of bodyChildren)
      if (node.parentNode === root) documentBody.append(node);
    bodyChildren.clear();
    restoreAttributes(documentBody);
    documentBody = null;
  }
  function clearDocumentWindow() {
    if (!documentWindow) return;
    clearDocumentBody();
    restoreAttributes(documentWindow);
    documentWindow = null;
    refreshDocumentLanguage();
    delete root.dataset.lbDocumentHost;
    if (documentWindowOwner === prefix) documentWindowOwner = null;
    refreshLanguageMatches();
    refreshSemanticDirection();
  }
  function projectDocumentWindow(node) {
    if (documentWindowOwner && documentWindowOwner !== prefix)
      throw Error("The browser document already has a Window");
    if (documentWindow !== node) {
      clearDocumentWindow();
      documentWindow = node;
      root.dataset.lbDocumentHost = "";
      documentWindowOwner = prefix;
    }
    projectAttributes(node, document.documentElement);
    refreshDocumentLanguage();
    const body = node.firstElementChild;
    if (body !== documentBody) {
      clearDocumentBody();
      documentBody = body;
      if (body) {
        for (const child of [...body.childNodes]) {
          bodyChildren.add(child);
          root.append(child);
        }
      }
    }
    if (body) projectAttributes(body, document.body);
  }

  let pendingHead = null;
  let headNodes = [], previousTitle;
  let scheduled = false;
  const scopedSheets = [];
  let wasm;
  const editors = new WeakMap();
  function setEditorSelection(node, start, end, direction) {
    // HTML email/url and temporal controls do not expose the Selection API.
    if (node.selectionStart !== null) node.setSelectionRange(start, end, direction);
  }
  function setEditorKind(node) {
    if (node.tagName !== "INPUT") return;
    const ed = editors.get(node);
    const kind = ed.password ? "password" : ed.kind;
    if (node.type !== kind) node.type = kind;
  }
  const spinners = new WeakMap();
  const pendingOptions = new WeakMap();
  const suggestions = new WeakMap();
  const pendingSuggestions = new WeakMap();
  let nextDatalistId = 0;
  function refreshDatalist(input) {
    const list = suggestions.get(input);
    if (list && input.type !== "password") input.setAttribute("list", list.id);
    else input.removeAttribute("list");
  }
  // :dir() uses the HTML first-strong algorithm, independent of author CSS.
  // Opposite sentinel letters distinguish neutral-only text without mutating
  // the actual label/editor, selection, clipboard or IME composition.
  const directionProbe = document.createElement("bdi");
  directionProbe.dir = "auto";
  function firstStrongDirection(value) {
    directionProbe.textContent = value + "A";
    const ltr = directionProbe.matches(":dir(ltr)");
    directionProbe.textContent = value + "א";
    const rtl = directionProbe.matches(":dir(rtl)");
    directionProbe.textContent = "";
    return ltr && rtl ? "" : rtl ? "rtl" : "ltr";
  }
  function directionText(node) {
    if(editors.has(node))return editors.get(node).password?"":node.value;
    const visibleText = child => {
      if (["rt","rp","bdi","bdo"].includes(child.localName)||child.hasAttribute?.("dir")) return "";
      if (child.nodeType === Node.TEXT_NODE) return child.data;
      return Array.from(child.childNodes, visibleText).join("");
    };
    return Array.from(node.childNodes,visibleText).join("");
  }
  function semanticDirection(node) {
    if(node.hasAttribute("data-lb-inline")) {
      const explicit=node.getAttribute("dir");
      if(explicit==="ltr"||explicit==="rtl")return explicit;
      if(node.localName==="bdi")return firstStrongDirection(directionText(node))||"ltr";
      return node.parentElement?semanticDirection(node.parentElement):contextDirection;
    }
    for(let current=node;current;current=authoredParent.get(current)||current.parentElement) {
      const explicit=current.getAttribute("data-lb-a-dir");
      if(explicit==="ltr"||explicit==="rtl")return explicit;
    }
    return (node.hasAttribute("data-lb-auto-text")?firstStrongDirection(directionText(node)):"")||contextDirection;
  }
  function refreshSemanticDirection(node=root) {
    if(!directionSelectors)return;
    const seen=new Set();
    function visit(current) {
      if(!current||seen.has(current))return;
      seen.add(current);
      if(current===root||current===directionRoot||current.hasAttribute("data-lb")||current.hasAttribute("data-lb-inline")) {
        const direction=semanticDirection(current);
        if(current.getAttribute("data-lb-semantic-dir")!==direction)
          current.setAttribute("data-lb-semantic-dir",direction);
      }
      for(const child of authoredChildren.get(current)||[])visit(child);
      if(richMounted.has(current))
        for(const child of current.querySelectorAll("[data-lb-inline]"))visit(child);
    }
    visit(node);
    if(node===root) {
      if(!documentWindow)visit(directionRoot);
      for(const current of elements.values())visit(current);
    }
    if(documentWindow&&seen.has(documentWindow))projectAttributes(documentWindow,document.documentElement);
    if(documentBody&&seen.has(documentBody))projectAttributes(documentBody,document.body);
  }
  function updateAutoText(node) {
    if (!node.hasAttribute("data-lb-auto-text")) return;
    const value = node.type === "password" ? "" :
      editors.has(node) ? node.value : (() => {
        if (!node.querySelector("ruby")) return node.textContent;
        const visibleText = child => {
          if (["rt","rp"].includes(child.localName)) return "";
          if (child.localName === "br") return "\n";
          if (child.nodeType === Node.TEXT_NODE) return child.data;
          return Array.from(child.childNodes, visibleText).join("");
        };
        return visibleText(node);
      })();
    directionProbe.textContent = value + "A";
    const ltr = directionProbe.matches(":dir(ltr)");
    directionProbe.textContent = value + "א";
    const rtl = directionProbe.matches(":dir(rtl)");
    directionProbe.textContent = "";
    // Neutral-only text inherits layout direction. Mixed text keeps browser
    // plaintext bidi's independent paragraph direction.
    const direction = ltr && rtl ? "" : rtl ? "rtl" : "ltr";
    if (node.style.getPropertyValue("--lb-auto-text-direction") !== direction) {
      if (direction) node.style.setProperty("--lb-auto-text-direction", direction);
      else node.style.removeProperty("--lb-auto-text-direction");
    }
    const bidi = direction ? "" : "isolate";
    if (node.style.getPropertyValue("--lb-auto-text-bidi") !== bidi) {
      if (bidi) node.style.setProperty("--lb-auto-text-bidi", bidi);
      else node.style.removeProperty("--lb-auto-text-bidi");
    }
    refreshSemanticDirection(node);
  }

  // Keep the author's CSS direction cascade. The companion inherited values
  // disable plaintext direction detection for explicitly directed subtrees.
  // CSSOM parses declarations, strings, custom vars, rules and priority; no
  // regex interpretation of CSS or selectors is needed.
  function annotateDirection(style) {
    const value = style.getPropertyValue("direction");
    if (!value) return;
    const priority = style.getPropertyPriority("direction");
    const word = value.trim().toLowerCase();
    const inherits = word === "inherit" || word === "unset";
    style.setProperty("--lb-explicit-text-direction", word === "initial" ? "ltr" : value, priority);
    style.setProperty("--lb-explicit-text-bidi", inherits ? "inherit" : "isolate", priority);
  }

  function annotateDirectionRules(rules) {
    for (const rule of rules) {
      if (rule.style && rule.selectorText) annotateDirection(rule.style);
      if (rule.cssRules) annotateDirectionRules(rule.cssRules);
    }
  }

  const themeProperties = new Set();

  function theme(variables) {
    for (const key of themeProperties) root.style.removeProperty(key);
    themeProperties.clear();
    if (!variables) {
      delete root.dataset.lbTheme;
      return;
    }
    // Values are generated solely from the C++ ThemeTokens palette.
    for (const declaration of variables.split(";")) {
      if (!declaration) continue;
      const colon = declaration.indexOf(":");
      const key = declaration.slice(0, colon);
      root.style.setProperty(key, declaration.slice(colon + 1));
      themeProperties.add(key);
    }
    root.dataset.lbTheme = "custom";
  }

  function error(reason) {
    status.role = "alert";
    status.textContent = String(reason);
    console.error(reason);
  }

  function releaseComponentScope(owner,keep=null) {
    const key=ownedComponentScopes.get(owner);
    if(key===undefined||key===keep)return;
    styles.get(key)?.style.remove();
    styles.delete(key);ownedComponentScopes.delete(owner);
  }

  function sheet(uris, scoped, owner=null) {
    const sharedKey=JSON.stringify([scoped,uris]);
    // Ordinary retained scopes remain shareable. Authored nested @scope
    // needs a guard bound to this exact component instance: another
    // component may reuse the same stylesheet in its ancestor chain.
    if(styles.has(sharedKey)) {
      if(owner!==null)releaseComponentScope(owner);
      return styles.get(sharedKey).token;
    }
    const ownerKey=JSON.stringify([scoped,uris,owner]);
    if(owner!==null&&styles.has(ownerKey)) {
      releaseComponentScope(owner,ownerKey);
      return styles.get(ownerKey).token;
    }
    const css = uris.map(uri => {
      if (typeof uri === "object") return runtimeStyle(uri.inline, scoped);
      if (!Object.hasOwn(bundle.css, uri)) throw Error("Unknown stylesheet " + uri);
      if (scoped && !Object.hasOwn(bundle.scoped, uri))
        throw Error("Move keyframes, font faces and registered properties to a global sheet: " + uri);
      return (scoped ? bundle.scoped : bundle.css)[uri];
    }).join("\n");
    const dedicated=scoped&&css.includes(COMPONENT_SCOPE_GUARD);
    if(dedicated&&owner===null)throw Error("Authored component scope needs a retained owner");
    const key=dedicated?ownerKey:sharedKey;
    const token=prefix+"s"+nextStyleToken++;
    const style=document.createElement("style");
    const componentGuard=':where([data-scope~="'+token+'"], [data-scope~="'+token+'"] *)';
    const projected=scoped?css.replaceAll(COMPONENT_SCOPE_GUARD,componentGuard):css;
    style.textContent=scoped?
      '@scope ([data-scope~="'+token+'"]) to (:scope [data-boundary]) {'+projected+'}':projected;
    const firstHeadSheet=headNodes.find(node=>node.tagName==="STYLE");
    if(!scoped&&firstHeadSheet)document.head.insertBefore(style,firstHeadSheet);
    else document.head.append(style);
    annotateDirectionRules(style.sheet.cssRules);
    registerLanguageRanges(css);
    if(owner!==null)releaseComponentScope(owner);
    styles.set(key,{token,style});
    if(dedicated)ownedComponentScopes.set(owner,key);
    return token;
  }

  function notify(id, event, value) {
    if (!wasm || !interactive(id)) return;
    wasm._lb_event(id, event, value);
    if (!scheduled) {
      scheduled = true;
      queueMicrotask(() => { scheduled = false; wasm._lb_flush(); });
    }
  }

  // Same ASCII finite decimal grammar as the native numeric editor.
  function parseSpinDecimal(text) {
    if(!/^-?(?:\d+(?:\.\d*)?|\.\d+)$/.test(text))return null;
    const value=Number(text);
    return Number.isFinite(value)&&!(value===0&&/[1-9]/.test(text))?value:null;
  }
  function refreshSpinRangeState(spin) {
    const text=spin.input.value;
    const value=spin.composing?null:text===String(spin.value??0)?(spin.value??0):parseSpinDecimal(text);
    const state=value===null||!(spin.minimum<spin.maximum)||!Number.isFinite(spin.maximum-spin.minimum)?"none":
      value<spin.minimum||value>spin.maximum?"out-of-range":"in-range";
    if(spin.node.dataset.lbRangeState!==state)spin.node.dataset.lbRangeState=state;
  }
  function restoreSpin(spin) {
    spin.input.value = String(spin.value ?? 0);
    spin.composing=false;
    refreshSpinRangeState(spin);
  }

  function refreshSpinFocus(spin) {
    const focused=document.activeElement===spin.input;
    spin.node.toggleAttribute("data-lb-focus",focused);
    spin.node.toggleAttribute("data-lb-focus-visible",focused&&spin.input.matches(":focus-visible"));
  }

  function createSpin(id, node) {
    const input = document.createElement("input");
    input.type = "text";
    input.inputMode = "decimal";
    input.setAttribute("role", "spinbutton");
    input.setAttribute("aria-label", "Value");
    const spin = {node,input, value:undefined, minimum:0, maximum:100, composing:false, buttons:[]};
    spinners.set(node, spin);
    const button = (label, direction, symbol) => {
      const el = document.createElement("button");
      el.type = "button";
      el.tabIndex = -1;
      el.setAttribute("aria-label", label);
      el.textContent = symbol;
      el.onpointerdown = event => event.preventDefault();
      el.onclick = () => {
        if (!interactive(id)) return;
        input.focus({preventScroll:true});
        notify(id, 8, direction);
      };
      spin.buttons.push(el);
      return el;
    };
    node.append(button("Decrease value", -1, "−"), input, button("Increase value", 1, "+"));
    restoreSpin(spin);
    input.oninput = event => {
      if(event.isComposing)spin.composing=true;
      refreshSpinRangeState(spin);
    };
    spin.compositionStart = () => { spin.composing=true; refreshSpinRangeState(spin); };
    spin.compositionEnd = () => { spin.composing=false; refreshSpinRangeState(spin); };
    input.addEventListener("compositionstart",spin.compositionStart);
    input.addEventListener("compositionend",spin.compositionEnd);
    input.onfocus = () => {
      input.select();
      refreshSpinFocus(spin);
      queueMicrotask(()=>refreshSpinFocus(spin));
    };
    input.onblur = () => {
      spin.node.removeAttribute("data-lb-focus");
      spin.node.removeAttribute("data-lb-focus-visible");
      restoreSpin(spin);
    };
    input.onpointerdown = () => queueMicrotask(()=>refreshSpinFocus(spin));
    input.onkeydown = event => {
      queueMicrotask(()=>refreshSpinFocus(spin));
      if (event.isComposing || event.ctrlKey || event.metaKey || event.altKey) return;
      const draft = input.value !== String(spin.value);
      const key = event.key;
      if (key === "Enter") {
        event.preventDefault();
        // The native editor accepts decimal text, not exponent notation.
        const number = parseSpinDecimal(input.value);
        if (number!==null) notify(id, 7, number);
        else restoreSpin(spin);
      } else if (key === "Escape") {
        event.preventDefault();
        restoreSpin(spin);
      } else if (key === "ArrowUp" || key === "ArrowDown"
        || (!draft && (key === "ArrowLeft" || key === "ArrowRight"))) {
        event.preventDefault();
        notify(id, 8, key === "ArrowUp" || key === "ArrowRight" ? 1 : -1);
      } else if (!draft && (key === "Home" || key === "End")) {
        event.preventDefault();
        notify(id, 9, key === "Home" ? -1 : 1);
      }
    };
  }

  // Manual popovers use the actual browser top layer, but C++ owns every
  // open/close transition. Logical DOM ancestry and widget handles stay stable.
  const overlays = new Map(), overlayOrder = [];
  let overlayScheduled = false;
  function clearProjectedSizes(node,o){
    if(!o.sizes)return;
    for(const [key,{prior,projected}] of Object.entries(o.sizes))if(node.style[key]===projected)node.style[key]=prior;
    o.sizes={};
  }
  function projectSize(node,o,key,value){
    o.sizes??={};
    const prior=o.sizes[key]?.prior??node.style[key];
    node.style[key]=value;
    o.sizes[key]={prior,projected:node.style[key]};
  }
  function overlayGeometry(node, o) {
    const [placement,align,dx,dy,padding,x,y,w,h,anchorId,flip,shift,matchWidth,matchHeight,fit] = o.values;
    let a = anchorId ? elements.get(anchorId)?.getBoundingClientRect() : {x,y,width:w,height:h};
    if (!a) return;
    clearProjectedSizes(node,o);
    const viewport={width:window.innerWidth,height:window.innerHeight};
    const inset=Math.min(padding, viewport.width/2,viewport.height/2);
    const vw=Math.max(0,viewport.width-2*inset),vh=Math.max(0,viewport.height-2*inset);
    node.style.position="fixed";node.style.margin="0";node.style.inset="auto";
    const authored=getComputedStyle(node);
    const maxW=Math.min(vw,parseFloat(authored.maxWidth)||Infinity),maxH=Math.min(vh,parseFloat(authored.maxHeight)||Infinity);
    projectSize(node,o,"maxWidth",maxW+"px");projectSize(node,o,"maxHeight",maxH+"px");
    if(matchWidth)projectSize(node,o,"width",Math.min(a.width,maxW)+"px");
    if(matchHeight)projectSize(node,o,"height",Math.min(a.height,maxH)+"px");
    const rtl=getComputedStyle(node).direction==="rtl";
    let size=node.getBoundingClientRect(),width=size.width,height=size.height;
    const available = p=>p===0?viewport.height-inset-a.y-a.height-dy:p===1?a.y-inset-dy:p===2?a.x-inset-dy:p===3?viewport.width-inset-a.x-a.width-dy:Infinity;
    let side=placement;
    if(flip && available(side)<(side<2?height:width)){
      const opposite=[1,0,3,2][side];
      const candidates=o.values.slice(24).length?o.values.slice(24):[opposite];
      for(const p of candidates)if(p!==undefined&&available(p)>available(side)){side=p;if(available(p)>=(p<2?height:width))break;}
    }
    if(fit&&side<4){
      if(side<2)projectSize(node,o,"maxHeight",Math.min(maxH,Math.max(0,available(side)))+"px");
      else projectSize(node,o,"maxWidth",Math.min(maxW,Math.max(0,available(side)))+"px");
      size=node.getBoundingClientRect();width=size.width;height=size.height;
    }
    const cross=(start,extent,length,reverse)=>start+(align===1?(extent-length)/2:((align===0)!==reverse)?0:extent-length);
    let left=x+dx,top=y+dy;
    if(side===0||side===1){left=cross(a.x,a.width,width,rtl)+(rtl?-dx:dx);top=side===0?a.y+a.height+dy:a.y-height-dy;}
    else if(side===2||side===3){left=side===2?a.x-width-dy:a.x+a.width+dy;top=cross(a.y,a.height,height,false)+dx;}
    else if(side===4){left=(viewport.width-width)/2+dx;top=(viewport.height-height)/2+dy;}
    if(shift){left=Math.max(inset,Math.min(left,viewport.width-inset-width));top=Math.max(inset,Math.min(top,viewport.height-inset-height));}
    node.style.left=left+"px";node.style.top=top+"px";
  }
  function queueOverlays() {
    if(overlayScheduled)return;
    overlayScheduled=true;
    queueMicrotask(()=>{overlayScheduled=false;for(const [id,o] of overlays) syncOverlay(id,o);});
  }
  function removeOrder(id){const i=overlayOrder.indexOf(id);if(i>=0)overlayOrder.splice(i,1);}
  function syncOverlay(id,o) {
    const node=elements.get(id);if(!node) return;
    let allowed=node.isConnected && !node.parentElement?.closest("[hidden],[inert]");
    for(let child=node,parent=node.parentElement;allowed&&parent;child=parent,parent=parent.parentElement)
      if(parent.tagName==="DETAILS"&&!parent.open&&!(child===parent.firstElementChild&&child.tagName==="SUMMARY")) allowed=false;
    const wants=o.requested && allowed;
    const modal=!!o.values[19], isDialog=node.tagName==="DIALOG";
    if(o.presented && (!wants || o.modal!==modal)){
      if(isDialog){if(node.open) node.close();}
      else if(node.matches(":popover-open"))node.hidePopover();
      o.presented=false;removeOrder(id);
      if(!wants && o.values[17]&&o.previous?.isConnected&&!o.previous.closest("[hidden],[inert]"))o.previous.focus({preventScroll:true});
    }
    node.hidden=!wants;
    if(!wants)return;
    node.style.pointerEvents=o.values[15]||!o.values[16]?"none":"auto";
    node.inert=!o.values[16];
    if(!o.presented){
      o.previous=document.activeElement;
      if(isDialog){if(modal)node.showModal();else node.show();}
      else {node.setAttribute("popover","manual");node.showPopover();}
      o.presented=true;o.modal=modal;overlayOrder.push(id);
      if(o.values[23]&&o.values[16]){
        const target=node.querySelector("input:not(:disabled),button:not(:disabled),select:not(:disabled),textarea:not(:disabled),[tabindex='0']");
        if(target)target.focus({preventScroll:true});else node.focus({preventScroll:true});
      }else if(!modal&&o.previous?.isConnected)o.previous.focus({preventScroll:true});
    }
    overlayGeometry(node,o);
  }
  function topOverlay(){
    // A modal document dialog takes precedence over any unrelated popover.
    for(let i=overlayOrder.length-1;i>=0;--i){const o=overlays.get(overlayOrder[i]);if(o?.presented&&o.modal)return overlayOrder[i];}
    return overlayOrder.at(-1);
  }
  document.addEventListener("keydown",event=>{
    if(event.key!=="Escape")return;
    const id=topOverlay(),o=overlays.get(id);if(!o?.presented)return;
    event.preventDefault();event.stopPropagation();
    if(o.values[21])notify(id,18,2);
  },true);
  document.addEventListener("pointerdown",event=>{
    const id=topOverlay(),o=overlays.get(id),node=elements.get(id);if(!o?.presented||!node)return;
    const r=node.getBoundingClientRect();
    const inside=node.contains(event.target)&&event.clientX>=r.left&&event.clientX<=r.right&&event.clientY>=r.top&&event.clientY<=r.bottom;
    if(inside)return;
    if(o.values[20]) {
      notify(id,18,1);
      if(!o.values[22]||o.modal){event.preventDefault();event.stopPropagation();}
    }else if(o.modal){event.preventDefault();event.stopPropagation();}
  },true);
  window.addEventListener("resize",queueOverlays);
  document.addEventListener("scroll",queueOverlays,true);

  // Files remain in the browser until a bounded read is explicitly requested.
  const selectedFileGrants = new Map(), pendingFileSelections = new Map();
  let selectedFileSerial = 0;
  function takeFileSelection(id) {
    const files = pendingFileSelections.get(id);
    pendingFileSelections.delete(id);
    return files ?? null;
  }
  function retainFile(file) {
    if (selectedFileSerial >= 2147483647) throw Error("File grants exhausted");
    const handle = ++selectedFileSerial;
    selectedFileGrants.set(handle, file);
    return handle;
  }
  function fileMetadata(handle) {
    const f=selectedFileGrants.get(handle);
    if (!f) throw Error("File grant expired");
    return f;
  }
  async function fileRead(handle, offset, count) {
    if (!Number.isSafeInteger(offset) || offset < 0 || !Number.isInteger(count) || count < 0 || count > 1048576)
      throw Error("Invalid file read range");
    return new Uint8Array(await fileMetadata(handle).slice(offset, offset+count).arrayBuffer());
  }
  // Canvas uses the existing C++ display list. The browser only plays it
  // back; user applications never supply JavaScript drawing callbacks.
  const canvasViews = new Map();
  function canvasGeometry(node) {
    const r=node.getBoundingClientRect(), s=getComputedStyle(node);
    const px=k=>parseFloat(s[k])||0;
    const left=px("borderLeftWidth")+px("paddingLeft"),right=px("borderRightWidth")+px("paddingRight");
    const top=px("borderTopWidth")+px("paddingTop"),bottom=px("borderBottomWidth")+px("paddingBottom");
    return {x:r.x+left,y:r.y+top,w:Math.max(0,r.width-left-right),h:Math.max(0,r.height-top-bottom),extraW:left+right,extraH:top+bottom};
  }
  function canvasNatural(v) {
    const g=canvasGeometry(v.el);
    v.el.style.setProperty("--lb-canvas-width", (v.naturalWidth+g.extraW)+"px");
    v.el.style.setProperty("--lb-canvas-height", (v.naturalHeight+g.extraH)+"px");
  }
  function queueCanvas(id, measure=false) {
    const v=canvasViews.get(id);if(!v)return;
    v.measure ||= measure;
    if(v.frame)return;
    v.frame=requestAnimationFrame(()=>{
      v.frame=0;
      if(!wasm || !v.el.isConnected || !canvasViews.has(id))return;
      try {
        const parent=v.el.parentElement;
        const w=parent?.clientWidth??0, h=parent?.clientHeight??0;
        if(v.measure || w!==v.availableWidth || h!==v.availableHeight) {
          v.measure=false;v.availableWidth=w;v.availableHeight=h;
          wasm._lb_canvas_measure?.(id,w,h);
          canvasNatural(v);
        }
        const g=canvasGeometry(v.el);v.geometry=g;
        if(g.w<=0 || g.h<=0)return;
        wasm._lb_canvas_frame?.(id,g.w,g.h,g.x,g.y);
      } catch(e) { error(e); }
    });
  }
  function setupCanvas(id,el) {
    const view={el,frame:0,measure:true,naturalWidth:0,naturalHeight:0,geometry:null,pointer:null};
    canvasViews.set(id,view);
    el.tabIndex=0;
    el.style.touchAction="none";
    view.observer=new ResizeObserver(()=>queueCanvas(id,true));
    view.observer.observe(el);
    const modifiers=e=>(e.ctrlKey?1:0)|(e.shiftKey?2:0)|(e.altKey?4:0)|(e.metaKey?8:0);
    const send=(action,event,key=0,dx=0,dy=0)=>{
      if(!wasm||(!interactive(id)&&action!==7&&action!==6))return;
      const g=canvasGeometry(el);
      wasm._lb_canvas_input?.(id,action,event.clientX??g.x,event.clientY??g.y,key,event.repeat?1:0,modifiers(event),dx,dy,g.x,g.y);
    };
    el.onpointerdown=e=>{
      if(!interactive(id)||view.pointer!==null||!e.isPrimary||e.button!==0)return;
      el.focus({preventScroll:true});view.pointer=e.pointerId;
      try{el.setPointerCapture(e.pointerId);}catch(_){}
      send(1,e);
    };
    el.onpointermove=e=>{if(e.isPrimary&&(view.pointer===null||view.pointer===e.pointerId))send(0,e);};
    el.onpointerup=e=>{
      if(view.pointer!==e.pointerId)return;view.pointer=null;send(2,e);
      if(el.hasPointerCapture(e.pointerId))el.releasePointerCapture(e.pointerId);
    };
    el.onpointercancel=el.onlostpointercapture=e=>{
      if(view.pointer!==e.pointerId)return;view.pointer=null;send(7,e);
    };
    el.onpointerenter=e=>send(4,e);el.onpointerleave=e=>send(3,e);
    el.onfocus=e=>send(5,e);el.onblur=e=>send(6,e);
    el.onwheel=e=>send(10,e,0,e.deltaX,e.deltaY);
    const key=e=>{
      const special={ArrowRight:1073741903,ArrowLeft:1073741904,ArrowDown:1073741905,ArrowUp:1073741906,Enter:13,Escape:27,Tab:9,Backspace:8,Delete:127};
      return special[e.key]??(e.key.length===1?e.key.toLowerCase().codePointAt(0):0);
    };
    el.onkeydown=e=>{const k=key(e);if(k&&k!==9){e.preventDefault();send(8,e,k);}};
    el.onkeyup=e=>{const k=key(e);if(k&&k!==9)send(9,e,k);};
    queueCanvas(id,true);
  }
  function captureCanvasPointer(id) {
    const v=canvasViews.get(id);
    if(!v||v.pointer===null||!interactive(id))return false;
    try{v.el.setPointerCapture(v.pointer);return v.el.hasPointerCapture(v.pointer);}catch(_){return false;}
  }
  function playbackCanvas(id,text) {
    const v=canvasViews.get(id);if(!v)return;
    const g=v.geometry??canvasGeometry(v.el), canvas=v.el;
    if(g.w<=0||g.h<=0)return;
    // Keep logical CSS dimensions independent of the HiDPI backing store.
    const scale=Math.min(devicePixelRatio||1,8192/Math.max(g.w,g.h),Math.sqrt(16777216/(g.w*g.h)));
    const width=Math.max(1,Math.round(g.w*scale)),height=Math.max(1,Math.round(g.h*scale));
    if(canvas.width!==width)canvas.width=width;
    if(canvas.height!==height)canvas.height=height;
    const ctx=canvas.getContext("2d");
    if(!ctx)throw Error("Canvas 2D context unavailable");
    const [imageData,commands]=JSON.parse(text);
    const images=imageData.map(([w,h,hex])=>{
      const image=document.createElement("canvas");image.width=w;image.height=h;
      const c=image.getContext("2d"), rgba=c.createImageData(w,h);
      for(let i=0;i<w*h;i++){
        const p=parseInt(hex.slice(i*8,i*8+8),16), a=p>>>24;
        rgba.data[i*4]=a?Math.min(255,Math.round(((p>>>16)&255)*255/a)):0;
        rgba.data[i*4+1]=a?Math.min(255,Math.round(((p>>>8)&255)*255/a)):0;
        rgba.data[i*4+2]=a?Math.min(255,Math.round((p&255)*255/a)):0;
        rgba.data[i*4+3]=a;
      }
      c.putImageData(rgba,0,0);return image;
    });
    // Reset even after an invalid frame; previous clips/composite state
    // must not contaminate the next retained frame.
    if(typeof ctx.reset==="function")ctx.reset();
    else canvas.width=width;
    ctx.save();ctx.scale(width/g.w,height/g.h);
    ctx.beginPath();ctx.rect(0,0,g.w,g.h);ctx.clip();
    const rgba=c=>"rgba("+c[0]+","+c[1]+","+c[2]+","+(c[3]/255)+")";
    function finish(p) {
      const [color,opacity,mode,style,strokeWidth,cap,join,dashOffset,dashes,gradient]=p;
      ctx.save();
      try {
      ctx.globalAlpha=Math.max(0,Math.min(1,opacity));
      // Canvas "copy" clears outside the shape, unlike Cairo SOURCE.
      // Erase only the painted shape and then paint the new source.
      ctx.globalCompositeOperation=mode===2?"lighter":"source-over";
      let paint=rgba(color);
      if(gradient){
        const [type,x,y,a,b,stops]=gradient;
        paint=type===1?ctx.createLinearGradient(x,y,a,b):ctx.createRadialGradient(x,y,0,x,y,Math.max(0,a));
        for(const [offset,c] of type===1?stops:b)paint.addColorStop(Math.max(0,Math.min(1,offset)),rgba(c));
      }
      if(style!==0 && strokeWidth>0){
        ctx.lineWidth=strokeWidth;ctx.lineCap=["butt","round","square"][cap];
        ctx.lineJoin=["miter","round","bevel"][join];ctx.setLineDash(dashes);ctx.lineDashOffset=dashOffset;
      }
      const draw=brush=>{if(style===0){ctx.fillStyle=brush;ctx.fill();}else if(strokeWidth>0){ctx.strokeStyle=brush;ctx.stroke();}};
      if(mode===1){
        ctx.globalAlpha=1;ctx.globalCompositeOperation="destination-out";draw("#000");
        ctx.globalAlpha=Math.max(0,Math.min(1,opacity));ctx.globalCompositeOperation="source-over";
      }
      draw(paint);
      } finally {ctx.restore();}
    }
    let depth=0;
    try {
      for(const [op,...a] of commands){
        if(op===0){ctx.save();depth++;}
        else if(op===1){if(depth<=0)throw Error("Unbalanced Canvas restore");ctx.restore();depth--;}
        else if(op===2)ctx.translate(a[0],a[1]);
        else if(op===3)ctx.transform(...a);
        else if(op===4){ctx.beginPath();ctx.rect(...a);ctx.clip();}
        else if(op===5){const [x,y,w,h,r,p]=a;if(w<=0||h<=0)continue;ctx.beginPath();ctx.roundRect(x,y,w,h,Math.min(Math.max(0,r),w/2,h/2));finish(p);}
        else if(op===6){const [x,y,w,h,p]=a;if(w<=0||h<=0)continue;ctx.beginPath();ctx.ellipse(x+w/2,y+h/2,w/2,h/2,0,0,Math.PI*2);finish(p);}
        else if(op===7){
          ctx.beginPath();
          for(const [verb,x,y,x1,y1,x2,y2] of a[0]){
            if(verb===0)ctx.moveTo(x,y);else if(verb===1)ctx.lineTo(x,y);
            else if(verb===2)ctx.bezierCurveTo(x1,y1,x2,y2,x,y);else ctx.closePath();
          }
          finish(a[1]);
        } else if(op===8){
          const [image,sx,sy,sw,sh,dx,dy,dw,dh,opacity,filter]=a;
          ctx.save();
          try {ctx.globalAlpha=opacity;ctx.imageSmoothingEnabled=filter!==0;
            ctx.drawImage(images[image],sx,sy,sw,sh,dx,dy,dw,dh);
          } finally {ctx.restore();}
        } else throw Error("Unknown Canvas command");
      }
      if(depth!==0)throw Error("Unbalanced Canvas save");
    } finally {while(depth-->0)ctx.restore();ctx.restore();}
  }

  // C++ orders candidates identically on every renderer. Native picture markup
  // projects the selected candidate, while decode failures try remaining
  // exported resources. Generation guards keep a stale decode from winning.
  const pictures=new Map();
  let pictureDensityTimer=0;
  let pictureDensity=window.devicePixelRatio||1;
  function watchPictureDensity() {
    // A monitor/zoom change normally triggers matchMedia or resize. Some
    // browsers (including density-only devtools emulation) omit both.
    // One cheap fallback while pictures exist, never a per-widget timer.
    if(!pictureDensityTimer) {
      pictureDensityTimer=setInterval(()=>{
        const next=window.devicePixelRatio||1;
        if(pictureDensity!==next) {pictureDensity=next;queueViewport();}
      },250);
      queueViewport();
    }
  }
  function forgetPicture(id) {
    const p=pictures.get(id);
    if(!p)return;
    ++p.generation;
    pictures.delete(id);
    if(!pictures.size){clearInterval(pictureDensityTimer);pictureDensityTimer=0;}
  }
  function projectPicture(id,text) {
    const p=pictures.get(id);
    if(!p)throw Error("Expected Picture");
    const uris=text?text.split("\n"):[];
    for(const uri of uris)if(!Object.hasOwn(bundle.images,uri))throw Error("Unknown picture source "+uri);
    const generation=++p.generation;
    let index=0;
    function next() {
      if(p.generation!==generation || pictures.get(id)!==p)return;
      if(index===uris.length){p.source.removeAttribute("srcset");p.img.removeAttribute("src");return;}
      const url=bundle.images[uris[index++]];
      // The final available URI is the real img fallback.
      p.source.srcset=url;
      p.img.src=bundle.images[uris.at(-1)];
      const decoded=p.img.decode();
      decoded.catch(()=>{if(p.generation===generation)next();});
    }
    next();
  }

  function create(id, kind) {
    const node = document.createElement(tags[kind]);
    elements.set(id, node);
    node.dataset.lb = names[kind];
    if(isValidationContainer(node)||kind===8||kind===9)node.dataset.lbValidation="valid";
    updateEmpty(node);
    if (kind === 79) setupCanvas(id,node);
    if(kind===80) {
      const source=document.createElement("source"),img=document.createElement("img");
      img.alt="";img.draggable=false;
      node.append(source,img);
      pictures.set(id,{source,img,generation:0});
      watchPictureDensity();
    }
    if(kind>=75&&kind<=77){
      const o={requested:kind===75,presented:false,values:[5,0,0,0,0,0,0,0,0,0,1,1,0,0,0,0,1,0,0,0,0,0,0,0]};
      overlays.set(id,o);node.dataset.lbContainer="";node.hidden=true;node.tabIndex=-1;
      if(kind===77)node.oncancel=event=>{event.preventDefault();if(o.values[21])notify(id,18,2);};
    }
    if ((kind >= 17 && kind <= 30) || (kind >= 44 && kind <= 52)) node.dataset.lbContainer = "";
    if (kind === 1) node.role = "toolbar";
    if (kind === 15) createSpin(id, node);
    if (kind === 16) node.role = "separator";
    const toggle = kind >= 10 && kind <= 12;
    const choice = kind === 13 || kind === 14;
    if (kind === 3 || toggle) node.type = "button";
    if (toggle) {
      node.role = ["checkbox", "radio", "switch"][kind - 10];
      node.setAttribute("aria-checked", "false");
      if(kind===11)node.setAttribute("data-lb-indeterminate","");
    }
    if (kind === 5) { node.type = "range"; node.dataset.lbRangeState="in-range"; }
    // HTML treats a missing value as unknown, not as zero.
    if (kind === 6) { node.lbProgressValue=0; node.setAttribute("value","0"); }
    if (kind === 8) node.type = "text";
    if (kind === 78) {
      node.type="file";
      node.lbFileGeneration=0;
      node.lbFileOpenGeneration=null;
      node.onclick=()=>{ if(interactive(id))node.lbFileOpenGeneration=node.lbFileGeneration; };
      const fileResult=files=>{
        const stale=node.lbFileOpenGeneration!==null && node.lbFileOpenGeneration!==node.lbFileGeneration;
        node.lbFileOpenGeneration=null;
        if(stale||!interactive(id)){node.value="";return;}
        pendingFileSelections.set(id,files);
        notify(id,19,0);
      };
      node.onchange=()=>fileResult(Array.from(node.files));
      node.oncancel=()=>fileResult(null);
    }
    if (kind === 61) node.type = "color";
    if (kind === 62) {
      node.type = "date";
      node.min = "0001-01-01";
      node.max = "9999-12-31";
      node.required = true;
    }
    if (kind === 2 || kind === 8 || kind === 9 || (kind >= 33 && kind <= 41) || kind === 53 || kind === 54) {
      node.setAttribute("data-lb-auto-text", "");
      node.dir = "auto";
    }
    let lastInput;
    function dispatch(event) {
      if (!wasm || !interactive(id)) return;
      const value = kind === 5 ? node.valueAsNumber : choice ? node.selectedIndex : 0;
      if (!Number.isFinite(value) || (kind === 5 && !node.validity.valid)) return;
      // Code 3 commits a preceding input, avoiding a second onChange
      // when the application only supplied the native change callback.
      notify(id, event === 2 && lastInput === value ? 3 : event, value);
      lastInput = event === 1 ? value : undefined;
    }
    if (kind===73) {
      // The C++ model owns state. Browser-generated toggles (including
      // fallback summary or find-in-page) cannot diverge from it.
      node.dataset.lbDisclosureOpen="0";
      node.ontoggle=()=>{
        const projected=node.dataset.lbDisclosureOpen==="1";
        if(node.open!==projected) node.open=projected;
      };
    }
    if (kind===74) node.onkeydown=event=>{
      if(event.repeat && (event.key===" " || event.key==="Enter")) event.preventDefault();
    };
    if (kind === 74) node.onclick = event => {
      event.preventDefault();
      if (interactive(id)) notify(id,17,0);
    };
    if (kind === 3 || toggle) node.onclick = event => {
      // C++ owns application submission/reset and reactive state, never DOM navigation.
      if (kind === 3) event.preventDefault();
      dispatch(0);
    };
    if (kind === 2) node.onclick = event => {
      if (!node.htmlFor || event.target.closest("a")) return;
      event.preventDefault();
      notify(id, 14, 0);
    };
    if (kind === 51) {
      node.noValidate = true;
      node.onsubmit = event => { event.preventDefault(); notify(id, 15, 0); };
      node.onreset = event => { event.preventDefault(); notify(id, 16, 0); };
    }
    if (toggle) {
      // Native toggles activate on a non-repeated Enter/Space press.
      // Let the browser provide keyboard activation, without auto-repeat.
      node.onkeydown = event => {
        if (event.repeat && (event.key === "Enter" || event.key === " ")) event.preventDefault();
      };
    }
    if (choice) node.onchange = () => dispatch(6);
    if (kind === 61) node.onchange = () => {
      if (interactive(id)) {
        const rgb = Number.parseInt(node.value.slice(1),16);
        if (Number.isFinite(rgb)) notify(id,13,rgb * 256 + 255);
      }
    };
    if (kind === 62) node.onchange = () => {
      if (interactive(id)) {
        const date = /^\d{4}-\d{2}-\d{2}$/.test(node.value) ? Number(node.value.replaceAll("-","")) : 0;
        notify(id,12,date);
      }
    };
    if (kind === 5) {
      node.oninput = () => dispatch(1);
      node.onchange = () => dispatch(2);
    }
    if (kind === 8 || kind === 9) {
      const ed = {composing:false, snapshot:null, acceptEnter:kind===9, acceptTab:false, kind:"text", password:false};
      editors.set(node, ed);
      const remember = () => {
        ed.snapshot = [node.selectionStart, node.selectionEnd, node.selectionDirection];
      };
      node.onbeforeinput = () => { if (!ed.composing) remember(); };
      node.oncompositionstart = () => { remember(); ed.composing = true; };
      node.oncompositionend = () => {
        updateAutoText(node);
        if (!ed.composing) return;
        ed.composing = false;
        dispatch(4);
        ed.snapshot = null;
      };
      node.oninput = event => {
        updateAutoText(node);
        if (ed.composing || event.isComposing) return;
        dispatch(4);
        ed.snapshot = null;
      };
      node.onkeydown = event => {
        if (ed.composing || event.isComposing || event.keyCode === 229) return;
        if (event.key === "Enter" && (!ed.acceptEnter || event.ctrlKey || event.metaKey)) {
          event.preventDefault();
          if (!node.validity.badInput) dispatch(5);
        }
        if (event.key === "Tab" && ed.acceptTab && !event.shiftKey) {
          event.preventDefault();
          if (!node.readOnly && interactive(id)) {
            remember();
            node.setRangeText("\t", node.selectionStart, node.selectionEnd, "end");
            updateAutoText(node);
            dispatch(4);
            ed.snapshot = null;
          }
        }
      };
      node.oncopy = node.oncut = event => {
        if (node.type === "password") event.preventDefault();
      };
    }
  }

  function textValue(id) {
    const node = elements.get(id);
    if (!node || !editors.has(node)) throw Error("Unknown text editor");
    return node.value;
  }

  function selectionIndex(value, byte) {
    const encoder = new TextEncoder();
    let bytes = 0, index = 0;
    for (const {segment} of new Intl.Segmenter(undefined,{granularity:"grapheme"}).segment(value)) {
      const next = bytes + encoder.encode(segment).length;
      if (next > byte) break;
      bytes = next;
      index += segment.length;
    }
    return index;
  }

  function validateRichCss(text) {
    // Match the native flat-declaration policy. Resource functions/escapes
    // are not allowed even inside custom properties.
    if (text.length > 1024*1024 || /[{}@\\\0]|\/\*|(?:url|image-set|src|image|paint|element)\s*\(/i.test(text))
      throw Error("Use resource-free rich inline declarations");
    const allowed = new Set(["color","background-color","font-family","font-size","font-weight","font-style","text-decoration","text-decoration-line","line-height"]);
    for (const declaration of text.split(";")) {
      if (!declaration.trim()) continue;
      const colon = declaration.indexOf(":");
      const name = declaration.slice(0,colon).trim().toLowerCase();
      let value = declaration.slice(colon+1).trim();
      const custom = name.startsWith("--");
      value = value.replace(/!\s*important$/i,"").trim();
      if(custom&&!value)value=" ";
      if (colon < 1 || (!custom && !allowed.has(name)) || value.includes("!") || !CSS.supports(name,value))
        throw Error("Invalid rich inline declaration: " + declaration);
      if (custom || /(?:var|env)\s*\(/i.test(value) || /^(inherit|initial|unset|revert|revert-layer)$/i.test(value)) continue;
      if (name === "font-size" && !/^(?:calc|min|max|clamp|abs|sign|hypot|round|mod|rem|pow|sqrt|log|exp|sin|cos|tan|asin|acos|atan|atan2)\(/i.test(value) && (!/^\+?(?:\d+(?:\.\d+)?|\.\d+)(?:e[+-]?\d+)?(?:px|in|cm|mm|q|pt|pc|em|rem|lh|rlh|ch|ex|cap|ic|rch|rex|rcap|ric|[sld]?v(?:w|h|i|b|min|max)|%)$/i.test(value) ||
          !Number.isFinite(parseFloat(value)) || parseFloat(value) <= 0))
        throw Error("Expected positive CSS length or percentage for inline font-size");
      if (name === "font-weight" && !/^(normal|bold)$/i.test(value))
        throw Error("Expected normal or bold");
      if (name === "font-style" && !/^(normal|italic)$/i.test(value))
        throw Error("Expected normal or italic");
      if (name.startsWith("text-decoration") && !/^(none|underline|line-through|underline\s+line-through|line-through\s+underline)$/i.test(value))
        throw Error("Unsupported inline text decoration");
      if (["color","background-color"].includes(name) && !/^(?:#(?:[0-9a-f]{3,4}|[0-9a-f]{6}|[0-9a-f]{8})|red|blue|green|black|white|transparent)$/i.test(value))
        throw Error("Expected a shared CSS color");
    }
  }

  function validateCss(text) {
    if (/[^a-z0-9_#.%:; ,()*+/!-]|\/\*|(?:url|image-set|src|image|paint|element)\s*\(/i.test(text))
      throw Error("Use a stylesheet for complex CSS or assets");
    for (const declaration of text.split(";")) {
      if (!declaration.trim()) continue;
      const colon = declaration.indexOf(":");
      const name = declaration.slice(0,colon).trim();
      let value = declaration.slice(colon+1).trim();
      // CSS.supports expects a value without priority. CSSOM applies the
      // declaration's priority when assigning the original cssText.
      value = value.replace(/!\s*important$/i, "").trim();
      if(name.startsWith("--")&&!value)value=" ";
      if (colon < 1 || value.includes("!") || !CSS.supports(name, value))
        throw Error("Invalid inline CSS declaration: " + declaration);
    }
  }

  function clearHead() {
    pendingHead = null;
    if (documentHeadOwner !== prefix) return;
    for (const node of headNodes) node.remove();
    headNodes = [];
    document.title = previousTitle;
    documentHeadOwner = null;
  }

  const authoredElement = ":where([data-lb], [data-lb-inline])";
  const nonWidget = ":where(:not([data-lb], [data-lb-inline]))";
  const structuralNames = new Set(["empty","first-child","last-child","only-child",
    "first-of-type","last-of-type","only-of-type","nth-child","nth-last-child","nth-of-type","nth-last-of-type"]);
  const anPlusB = /^(?:odd|even|[+-]?\d+|[+-]?(?:\d+)?n(?:\s*[+-]\s*\d+)?)$/i;
  function structuralProjection(name, formula, knownType) {
    if(name==="empty")return ":is([data-lb-empty], "+nonWidget+":empty, :where([data-lb-inline]):empty)";
    const ofType=name.endsWith("of-type"), only=name.startsWith("only-");
    const direction=name.includes("last")?"nth-last-child":"nth-child";
    const pattern=formula||"1";
    if(!ofType) {
      const match=direction+"("+pattern+" of "+authoredElement+")";
      return ":is("+authoredElement+":"+match+(only?":where(:nth-last-child(1 of "+authoredElement+"))":"")
        +", "+nonWidget+":"+(only?"only-child":name+(formula?"("+formula+")":""))+")";
    }
    // Multiple widget types share the same HTML tag (e.g. Button and
    // CheckBox). Filter by logical widget identity, with zero-weight
    // filters so each translated pseudo-class still has specificity (0,1,0).
    const widgetArms=(knownType?[knownType]:names.filter(Boolean)).map(type=>{
      const filter=':where([data-lb="'+type+'" i])';
      return filter+":"+direction+"("+pattern+" of "+filter+")"+(only?":where(:nth-last-child(1 of "+filter+"))":"");
    });
    const native=":"+name+(formula?"("+formula+")":"");
    return ":is("+[...widgetArms,":where([data-lb-inline])"+native,nonWidget+native].join(", ")+")";
  }

  function projectStructural(compound, strict) {
    const knownType=compound.match(/^[a-z][a-z0-9_-]*:where\(\[data-lb="([a-z0-9_-]+)" i\]/i)?.[1]
      || (/^body(?=[:.#\[]|$)/i.test(compound)?"Body":null);
    let output="", depth=0, quote="";
    for(let i=0;i<compound.length;) {
      const c=compound[i];
      if(c==="\\") {output+=compound.slice(i,i+2);i+=2;continue;}
      if(quote) {output+=c;if(c===quote)quote="";++i;continue;}
      if(c==='"'||c==="'"){quote=c;output+=c;++i;continue;}
      if(!depth&&c===":"&&compound[i+1]!==":") {
        const part=compound.slice(i).match(/^:([a-z-]+)(?:\(([^()]*)\))?/i);
        if(part&&structuralNames.has(part[1].toLowerCase())) {
          const name=part[1].toLowerCase(), formula=part[2]?.trim();
          const functional=name.startsWith("nth-");
          if((functional&&formula&&anPlusB.test(formula))||(!functional&&part[2]===undefined)) {
            output+=strict?"":structuralProjection(name,formula,knownType);
            i+=part[0].length;continue;
          }
          if(strict)throw Error("Expected supported structural pseudo-class");
        }
      }
      if(c==="("||c==="[")++depth;
      else if(c===")"||c==="]")--depth;
      output+=c;++i;
    }
    return output;
  }

  // Attribute values on some widgets are represented by native state or
  // browser-owned markup. These private markers expose authored semantics
  // without changing HTML behavior, and provide case-sensitive matching
  // even in Chromium versions without the CSS 's' modifier.
  const projectedAttributeNames=new Set(["dir","lang","disabled","hidden","checked","open","required","readonly"]);
  const sensitiveAttributeNames=new Set(["id","class","name","href","title","value","datetime","cite","style"]);
  const attributeIdent=String.raw`[-_a-z\u0080-\uFFFF][-_a-z0-9\u0080-\uFFFF]*`;
  const attributeString=String.raw`(?:"(?:[^"\\]|\\.)*"|'(?:[^'\\]|\\.)*')`;
  const attributeGrammar=String.raw`\[\s*(${attributeIdent})(?:\s*([~|^$*]?=)\s*(${attributeString}|${attributeIdent})(?:\s*([is]))?)?\s*\]`;
  const attributePattern=new RegExp("^"+attributeGrammar+"$","i");

  function projectAttribute(raw) {
    // Remove comments outside strings; quoted values remain byte-for-byte.
    let clean="",quote="";
    for(let i=0;i<raw.length;++i) {
      const c=raw[i];
      if(c==="\\"){clean+=raw.slice(i,i+2);++i;continue;}
      if(quote){clean+=c;if(c===quote)quote="";continue;}
      if(c==='"'||c==="'"){quote=c;clean+=c;continue;}
      if(raw.startsWith("/*",i)) {
        const end=raw.indexOf("*/",i+2);
        if(end<0)return raw;
        clean+=" ";i=end+1;continue;
      }
      clean+=c;
    }
    const match=clean.match(attributePattern);
    if(!match)return raw;
    let [,original,operator,value,flag]=match;
    const name=original.toLowerCase(), mode=flag?.toLowerCase();
    if(projectedAttributeNames.has(name)) {
      if(!operator)return '[data-lb-a-'+name+']';
      const fold=mode==="i"||(!mode&&(name==="dir"||name==="lang"));
      return '[data-lb-a-'+name+operator+value+(fold?' i':'')+']';
    }
    if(mode==="s"&&(sensitiveAttributeNames.has(name)||name.startsWith("data-")))
      return '['+original+operator+value+']';
    return raw;
  }

  const widgetDataAttributes=new WeakMap();
  function setWidgetDataAttributes(node,wire) {
    if(wire.length>200000)throw Error("Data attributes too large");
    const next=new Map();let total=0;
    if(wire&&!wire.endsWith("\n"))throw Error("Incomplete data attributes");
    for(const line of wire?wire.slice(0,-1).split("\n"):[]) {
      const equal=line.indexOf("="), name=line.slice(0,equal), hex=line.slice(equal+1);
      if(equal<0||!/^data-[a-z0-9_.-]+$/.test(name)||name.length>128||name.startsWith("data-lb")||
         next.has(name)||hex.length%2||!/^[a-f0-9]*$/.test(hex)||next.size>=256)
        throw Error("Invalid data attribute");
      total+=hex.length/2;if(total>65536)throw Error("Data attributes too large");
      const bytes=new Uint8Array(hex.length/2);
      for(let i=0;i<bytes.length;++i)bytes[i]=parseInt(hex.slice(i*2,i*2+2),16);
      const value=new TextDecoder("utf-8",{fatal:true,ignoreBOM:true}).decode(bytes);
      if(value.includes("\0"))throw Error("NUL in data attribute");
      next.set(name,value);
    }
    for(const name of widgetDataAttributes.get(node)||[])if(!next.has(name))node.removeAttribute(name);
    for(const [name,value] of next)node.setAttribute(name,value);
    widgetDataAttributes.set(node,[...next.keys()]);
  }

  function projectRuntimeAttributes(source, featureQueries=false) {
    const preludes=featureQueries&&/@supports/i.test(source)?runtimeFeaturePreludes(source):null;
    let output="",quote="",depth=0;
    for(let i=0;i<source.length;++i) {
      const prelude=preludes?.get(i);
      if(prelude){output+=prelude.text;i=prelude.end-1;continue;}
      const c=source[i];
      if(c==="\\"){output+=source.slice(i,i+2);++i;continue;}
      if(quote){output+=c;if(c===quote)quote="";continue;}
      if(c==='"'||c==="'"){quote=c;output+=c;continue;}
      if(source.startsWith("/*",i)) {
        const end=source.indexOf("*/",i+2);
        if(end<0)throw Error("Unterminated CSS comment");
        output+=source.slice(i,end+2);i=end+1;continue;
      }
      if(!depth&&c===":"&&source.slice(i).match(/^:dir\(/i)) {
        const opening=i+4,end=functionalEnd(source,opening);
        const raw=source.slice(opening+1,end).replace(/\/\*[\s\S]*?\*\//g," ").trim();
        const ident=/^(?:[-_a-z\u0080-\uFFFF]|\\(?:[0-9a-f]{1,6}\s?|[^\r\n\f]))(?:[-_a-z0-9\u0080-\uFFFF]|\\(?:[0-9a-f]{1,6}\s?|[^\r\n\f]))*$/i;
        if(!ident.test(raw))throw Error("Expected one :dir() identifier");
        const direction=raw.replace(/\\(?:([0-9a-f]{1,6})\s?|([^\r\n\f]))/gi,(_,hex,char)=>{
          const code=hex?parseInt(hex,16):0;
          return hex?(code>0&&code<=0x10ffff?String.fromCodePoint(code):"\uFFFD"):char;
        }).toLowerCase();
        output+='[data-lb-semantic-dir="'+(direction==="rtl"||direction==="ltr"?direction:"never")+'"]';
        i=end;continue;
      }
      if(!depth&&c===":"&&source.slice(i).match(/^:lang\(/i)) {
        const opening=i+5,end=functionalEnd(source,opening);
        output+=projectLanguageRanges(source.slice(opening+1,end));
        i=end;continue;
      }
      if(!depth&&c==="[") {
        let q="",end=i+1;
        for(;end<source.length;++end) {
          const t=source[end];
          if(t==="\\"){++end;continue;}
          if(q){if(t===q)q="";continue;}
          if(t==='"'||t==="'"){q=t;continue;}
          if(source.startsWith("/*",end)) {
            const close=source.indexOf("*/",end+2);if(close<0)break;
            end=close+1;continue;
          }
          if(t==="]")break;
        }
        if(end<source.length&&source[end]==="]") {
          output+=projectAttribute(source.slice(i,end+1));i=end;continue;
        }
      }
      if(c==="{")++depth;
      else if(c==="}")--depth;
      output+=c;
    }
    return output;
  }

  function functionalEnd(text,start) {
    let depth=0,quote="";
    for(let i=start;i<text.length;++i) {
      const c=text[i];
      if(c==="\\"){++i;continue;}
      if(quote){if(c===quote)quote="";continue;}
      if(c==='"'||c==="'"){quote=c;continue;}
      if(c==="("||c==="[")++depth;
      else if(c===")"||c==="]") {
        if(--depth===0)return i;
      }
    }
    throw Error("Unbalanced selector function");
  }
  // Keep the control applicability and specificity in sync with
  // bundle.py and the shared native selector matcher.
  const enabledControls=["Button","CheckBox","RadioButton","Switch","Slider","SpinBox",
    "ComboBox","Select","TextInput","TextArea","ColorPicker","DatePicker","FileInput","Fieldset"];
  const checkedControls=["CheckBox","RadioButton","Switch"];
  function projectControlState(name) {
    if(name==="default"||name==="indeterminate") {
      const types=name==="default"?["Button","CheckBox","RadioButton"]:["RadioButton","CheckBox","ProgressBar"];
      const guard=types.map(type=>'[data-lb="'+type+'" i]').join(", ");
      return ':is(:where('+guard+')[data-lb-'+name+'], :where(:not([data-lb], [data-lb-inline])):'+name+')';
    }
    if(name==="link")return ':is(:where([data-lb-inline]):any-link, :where(:not([data-lb-inline])):link)';
    if(name==="visited")return ':where(:not([data-lb-inline])):visited';
    if(["open","popover-open","modal"].includes(name)) {
      const types={"open":["Details","Dialog","ComboBox","Select"],"popover-open":["Popup"],"modal":["Dialog"]}[name];
      const guard=":where("+types.map(kind=>'[data-lb="'+kind+'" i]').join(", ")+")";
      return ":is("+guard+":"+name+", "+nonWidget+":"+name+")";
    }
    const editors=':where([data-lb="TextInput" i], [data-lb="TextArea" i])';
    if(name==="focus"||name==="focus-visible") {
      const spin=':where([data-lb="SpinBox" i])',other=':where(:not([data-lb="SpinBox" i]))';
      return ':is('+spin+'[data-lb-'+name+'], '+other+':'+name+')';
    }
    if(name==="in-range"||name==="out-of-range") {
      const guard=':where([data-lb="Slider" i], [data-lb="SpinBox" i]):where(:not([data-lb-a-disabled], [data-lb-a-disabled] *))';
      return ':is('+guard+'[data-lb-range-state="'+name+'"], '+nonWidget+':'+name+')';
    }
    if(name==="user-valid"||name==="user-invalid") {
      const candidate=':where(:not([data-lb-a-disabled], [data-lb-a-disabled] *, [data-lb-a-readonly])[data-lb-validation-interacted])';
      return ':is('+editors+candidate+'[data-lb-validation="'+name.slice(5)+'"], '+nonWidget+':'+name+')';
    }
    if(name==="valid"||name==="invalid") {
      const candidate=':where(:not([data-lb-a-disabled], [data-lb-a-disabled] *, [data-lb-a-readonly]))';
      const containers=':where([data-lb="Form" i], [data-lb="Fieldset" i])';
      return ':is('+editors+candidate+'[data-lb-validation="'+name+'"], '+containers+'[data-lb-validation="'+name+'"], '+nonWidget+':'+name+')';
    }
    if(name==="required"||name==="optional") {
      const state=name==="required"?"[data-lb-a-required]":":not([data-lb-a-required])";
      return ":is("+editors+state+", "+nonWidget+":"+name+")";
    }
    if(name==="placeholder-shown")
      return ':is('+editors+':where([placeholder]:not([placeholder=""])):placeholder-shown, '+nonWidget+':placeholder-shown)';
    if(name==="read-only"||name==="read-write") {
      const writable=':where([data-lb="TextInput" i], [data-lb="TextArea" i], [data-lb="SpinBox" i]):not([data-lb-a-disabled], [data-lb-a-disabled] *, [data-lb-a-readonly])';
      const state=name==="read-write"?writable:authoredElement+":not("+writable+")";
      return ":is("+state+", "+nonWidget+":"+name+")";
    }
    const types=name==="checked"?checkedControls:enabledControls;
    const guard=":where("+types.map(kind=>'[data-lb="'+kind+'" i]').join(", ")+")";
    const condition="[data-lb-a-disabled], [data-lb-a-disabled] *";
    const state=name==="checked"?"[data-lb-a-checked]:where(:not([data-lb-indeterminate]))":
      (name==="enabled"?":not(":":is(")+condition+")";
    return ":is("+guard+state+", :where(:not([data-lb], [data-lb-inline])):"+name+")";
  }
  function projectFunctions(compound,scoped,level) {
    let projected="",validation="",quote="",brackets=0;
    for(let i=0;i<compound.length;) {
      const c=compound[i];
      if(c==="\\"){const raw=compound.slice(i,i+2);projected+=raw;validation+=raw;i+=2;continue;}
      if(quote){projected+=c;validation+=c;if(c===quote)quote="";++i;continue;}
      if(c==='"'||c==="'"){quote=c;projected+=c;validation+=c;++i;continue;}
      if(c==="[")++brackets;
      else if(c==="]")--brackets;
      if(!brackets&&c===":"&&compound[i+1]!==":"&&compound[i-1]!==":") {
        const simple=compound.slice(i).match(/^:([a-z0-9_-]+)(?![a-z0-9_-])/i);
        if(simple&&["enabled","disabled","checked","required","optional","read-only","read-write","placeholder-shown","open","popover-open","modal","valid","invalid","user-valid","user-invalid","in-range","out-of-range","focus","focus-visible","link","visited","default","indeterminate"].includes(simple[1].toLowerCase())&&
           compound[i+simple[0].length]!=="(") {
          projected+=projectControlState(simple[1].toLowerCase());
          validation+=simple[0];i+=simple[0].length;continue;
        }
        const part=compound.slice(i).match(/^:([a-z-]+)\(/i);
        if(part) {
          const name=part[1].toLowerCase(),opening=i+part[0].length-1,end=functionalEnd(compound,opening);
          const inner=compound.slice(opening+1,end);
          if(["is","where","not","has"].includes(name)) {
            projected+=":"+name+"("+projectRuntimeSelector(inner,scoped,true,name==="has",level+1,name==="is"||name==="where")+")";
            i=end+1;continue;
          }
          // CSSOM may canonicalize an escaped pseudo-class name after the
          // pre-parser. Preserve the same logical marker for that spelling.
          if(name==="dir") {
            const direction=inner.trim().toLowerCase();
            projected+='[data-lb-semantic-dir="'+(direction==="rtl"||direction==="ltr"?direction:"never")+'"]';
            i=end+1;continue;
          }
          // CSSOM already validated the language-range argument. Keep the
          // browser's native :lang() matching and one pseudo-class weight.
          if(name==="lang") {
            projected+=compound.slice(i,end+1);i=end+1;continue;
          }
          if(name==="nth-child"||name==="nth-last-child") {
            // An+B cannot contain nested functions; locate its separator
            // before projecting the independent selector-list grammar.
            const filtered=inner.match(/^\s*(.*?)\s+of\s+([\s\S]+)$/i);
            if(filtered&&anPlusB.test(filtered[1].trim())) {
              projected+=":"+name+"("+filtered[1].trim()+" of "+projectRuntimeSelector(filtered[2],scoped,true,false,level+1)+")";
              i=end+1;continue;
            }
          }
          const raw=compound.slice(i,end+1);projected+=raw;validation+=raw;i=end+1;continue;
        }
      }
      projected+=c;validation+=c;++i;
    }
    return {projected,validation};
  }
  const COMPONENT_SCOPE_GUARD=":where([data-lb-component-scope-placeholder], [data-lb-component-scope-placeholder] *)";
  function projectRuntimeSelector(selectorText,scoped=false,logical=false,relative=false,level=0,forgiving=false) {
    if(level>16)throw Error("CSS selector nesting exceeds 16 levels");
    if(!selectorText.trim())return "";
    const arms=[];
    let start=0,depth=0,quote="";
    for(let i=0;i<selectorText.length;++i) {
      const c=selectorText[i];
      if(c==="\\"){++i;continue;}
      if(quote){if(c===quote)quote="";continue;}
      if(c==='"'||c==="'"){quote=c;continue;}
      if(c==="("||c==="[")++depth;
      else if(c===")"||c==="]")--depth;
      else if(c===","&&!depth){arms.push(selectorText.slice(start,i).trim());start=i+1;}
    }
    arms.push(selectorText.slice(start).trim());
    const ident="[a-z_\u0080-\uFFFF-][a-z0-9_\u0080-\uFFFF-]*";
    const compound=new RegExp("^(?:(?:"+ident+"|\\*)?(?:(?:[.#]"+ident+")|:(?:root|scope|focus|focus-visible|focus-within|hover|active|any-link|link|visited|default|indeterminate|enabled|disabled|checked|required|optional|read-only|read-write|placeholder-shown|open|popover-open|modal|valid|invalid|user-valid|user-invalid|in-range|out-of-range)|"+attributeGrammar+")*)$","i");
    // CSSOM serializes the selectors. Split top-level combinators only;
    // never split an escaped identifier, string, bracket or function.
    const projectArm=arm=>{
      const parts=[];
      let start=0,depth=0,quote="";
      const flush=end=>{if(end>start)parts.push({compound:arm.slice(start,end)});};
      for(let i=0;i<arm.length;++i) {
        const c=arm[i];
        if(c==="\\") {
          if(/[0-9a-f]/i.test(arm[i+1]||"")) {
            let n=0;
            while(n<6 && /[0-9a-f]/i.test(arm[i+1]||"")) {++i;++n;}
            if(/\s/.test(arm[i+1]||""))++i;
          } else ++i;
          continue;
        }
        if(quote){if(c===quote)quote="";continue;}
        if(c==='"'||c==="'"){quote=c;continue;}
        if(c==="("||c==="["){++depth;continue;}
        if(c===")"||c==="]"){--depth;continue;}
        if(!depth&&(/[>+~\s]/.test(c))) {
          flush(i);
          let end=i+1;
          while(end<arm.length&&/[>+~\s]/.test(arm[end]))++end;
          parts.push({separator:arm.slice(i,end)});
          start=end;i=end-1;
        }
      }
      flush(arm.length);
      const projectedParts=parts.map((part,index)=>{
        if(part.separator!==undefined)return part.separator;
        // A scope qualifier belongs to the originating element, never
        // after its pseudo-element. CSSOM canonicalizes legacy :before/:after.
        const pseudo=part.compound.match(/::?(before|after)$|::(placeholder|marker|backdrop)$/i);
        if(pseudo&&(index!==parts.length-1||relative||level))throw Error("Generated pseudo-element must be a terminal selector");
        const origin=pseudo?part.compound.slice(0,-pseudo[0].length)||"*":part.compound;
        const functions=projectFunctions(origin,scoped,level);
        if(scoped&&(!part.compound||!compound.test(projectStructural(functions.validation,true))))
          throw Error("Expected supported scoped CSS selector");
        let projected=functions.projected.replace(/^([a-z][a-z0-9_-]*)(?=[:.#\[]|$)/i,(match,name)=>{
          const target=name.toLowerCase()==="menu"?"listmenu":name.toLowerCase()==="popover"?"popup":name.toLowerCase();
          const kind=names.findIndex(value=>value?.toLowerCase()===target);
          return kind<0||name.toLowerCase()==="body"?match:tags[kind]+':where([data-lb="'+names[kind]+'" i]'+(["span","br"].includes(name.toLowerCase())?', [data-lb-inline]':'')+')';
        });
        // Restrict *every* compound to the inclusive component scope, not
        // only the subject. Neither condition changes CSS specificity.
        projected=projectStructural(projected,false);
        if(scoped)projected+=typeof scoped==="string"?scoped:":where(:scope, :scope *)";
        const anchorOnly=!scoped&&logical&&[":scope",":where(:scope)",":root"].includes(origin.toLowerCase());
        if(scoped||logical&&!anchorOnly)projected+=authoredElement;
        if(pseudo)projected+="::"+(pseudo[1]||pseudo[2]).toLowerCase();
        return projected;
      });
      // The real Body's authored children live in the framework's
      // safe-area host. Treat that one internal wrapper as transparent.
      const alternatives=[projectedParts.join("")];
      if(relative&&parts[0]?.separator?.includes(">"))
        alternatives.push(" > :where([data-lb-document-host]) > "+projectedParts.slice(1).join("").trimStart());
      for(let i=1;i+1<parts.length;++i) {
        if(!parts[i].separator?.includes(">")||!parts[i-1].compound)continue;
        const type=parts[i-1].compound.match(/^[a-z][a-z0-9_-]*/i)?.[0];
        if(type&&type.toLowerCase()!=="body")continue;
        const variant=[...projectedParts];
        variant[i-1]+=':where(body[data-lb="Body" i])';
        variant[i]=' > :where([data-lb-document-host]) > ';
        alternatives.push(variant.join(""));
      }
      return alternatives.join(", ");
    };
    const result=[];
    for(const arm of arms) {
      try { result.push(projectArm(arm)); }
      catch(error) { if(!forgiving)throw error; }
    }
    return result.join(", ");
  }

  // CSSOM serializes nested relative selectors with the explicit parent
  // reference. Split arms and replace only unquoted, unescaped & tokens.
  // Lower before projecting widget types and component boundaries.
  function runtimeNestedSelector(text,parent,allowRelative=false) {
    const reference=parent===null?":where(:scope)":":is("+parent+")";
    const arms=[];
    let arm="",quote="",brackets=0,parens=0,explicit=false;
    const flush=()=>{
      const clean=arm.trim();
      if(!clean)throw Error("Empty nested CSS selector");
      const relative=/^[>+~|]/.test(clean);
      if(relative&&parent===null&&!allowRelative)throw Error("Relative selector requires a parent rule");
      arms.push(parent!==null&&(relative||!explicit)?reference+" "+clean:allowRelative&&relative?":where(:scope) "+clean:clean);
      arm="";explicit=false;
    };
    for(let i=0;i<text.length;++i) {
      const ch=text[i];
      if(ch==="\\") {
        const escape=text.slice(i).match(/^\\(?:[0-9a-f]{1,6}\s?|[^\r\n\f])/i);
        if(!escape)throw Error("Invalid CSS selector escape");
        arm+=escape[0];i+=escape[0].length-1;continue;
      }
      if(quote) {arm+=ch;if(ch===quote)quote="";continue;}
      if(ch==="'"||ch==='"'){quote=ch;arm+=ch;continue;}
      if(ch==="[")++brackets;
      else if(ch==="]")--brackets;
      else if(ch==="(")++parens;
      else if(ch===")")--parens;
      if(ch===","&&!brackets&&!parens){flush();continue;}
      if(ch==="&"&&!brackets){arm+=reference;explicit=true;}
      else arm+=ch;
      if(arm.length>65536)throw Error("Expanded selector too long");
    }
    flush();
    const result=arms.join(", ");
    if(result.length>65536)throw Error("Expanded selector too long");
    return result;
  }

  function runtimeScopeSelector(text,relative) {
    const arms=[];
    let arm="",quote="",brackets=0,parens=0,explicit=false;
    const flush=()=>{
      const clean=arm.trim();
      if(!clean)throw Error("Empty scoped selector");
      arms.push(relative&&(/^[>+~|]/.test(clean)||!explicit)?":where(:scope) "+clean:clean);
      arm="";explicit=false;
    };
    for(let i=0;i<text.length;++i) {
      const ch=text[i];
      if(ch==="\\") {
        const escape=text.slice(i).match(/^\\(?:[0-9a-f]{1,6}\s?|[^\r\n\f])/i);
        if(!escape)throw Error("Invalid CSS selector escape");
        arm+=escape[0];i+=escape[0].length-1;continue;
      }
      if(quote){arm+=ch;if(ch===quote)quote="";continue;}
      if(ch==="'"||ch==='"'){quote=ch;arm+=ch;continue;}
      if(ch==="[")++brackets;
      else if(ch==="]")--brackets;
      else if(ch==="(")++parens;
      else if(ch===")")--parens;
      if(ch===","&&!brackets&&!parens){flush();continue;}
      if(!brackets&&ch==="&"){arm+=":where(:scope)";explicit=true;}
      else {
        if(!brackets&&ch===":"&&/^:scope(?![a-z0-9_-])/i.test(text.slice(i)))explicit=true;
        arm+=ch;
      }
    }
    flush();
    return arms.join(", ");
  }

  // Runtime CSS is already resource-validated (including escapes) before
  // this lexer is used. Retain token boundaries before CSSOM can discard
  // unsupported arms of a forgiving selector list.
  function featureTokens(source) {
    const pattern=/\/\*[\s\S]*?\*\/|"[^"\r\n\f]*"|'[^'\r\n\f]*'|[a-z0-9_\u0080-\uFFFF-]+|[ \t\r\n\f]+|[\s\S]/gi;
    return Array.from(source.matchAll(pattern),match=>{
      const raw=match[0],c=raw[0];
      if(c==="'"||c==='"') {
        if(raw.length<2||raw.at(-1)!==c)throw Error("Unterminated runtime CSS string");
        return {kind:"string",raw,start:match.index};
      }
      const kind=raw.startsWith("/*")?"comment":/^[ \t\r\n\f]$/.test(c)?"space":
        /^[a-z0-9_\u0080-\uFFFF-]$/i.test(c)?"name":c;
      return {kind,raw,start:match.index};
    });
  }
  const featureTrivia=t=>t.kind==="space"||t.kind==="comment";
  const featureRaw=parts=>parts.map(t=>t.raw).join("");
  const featureIdent=/^(?:[a-z_\u0080-\uFFFF]|-(?:[a-z_\u0080-\uFFFF-]))/i;
  const featureClosers={"(":")","[":"]","{":"}"};
  function featureClose(parts,start) {
    const stack=[];
    for(let i=start;i<parts.length;++i) {
      const kind=parts[i].kind;
      if(Object.hasOwn(featureClosers,kind)) {
        if(stack.length>=128)throw Error("Runtime feature nesting limit");
        stack.push(featureClosers[kind]);
      } else if([")","]","}"].includes(kind)) {
        if(stack.pop()!==kind)throw Error("Unbalanced runtime feature query");
        if(!stack.length)return i;
      }
    }
    throw Error("Unclosed runtime feature query");
  }
  const featureTypes=new Set([...names.filter(Boolean).map(s=>s.toLowerCase()),...inlineTags,"html","body","menu","popover"]);
  const featurePseudos=new Set(("root focus focus-visible focus-within scope enabled disabled checked required optional read-only read-write placeholder-shown open popover-open modal valid invalid user-valid user-invalid in-range out-of-range hover active any-link link visited default indeterminate").split(" "));
  const featureGeneratedHosts=new Set("label button panel toolbar form div address article aside footer header hgroup main nav section search figure figcaption h1 h2 h3 h4 h5 h6 p pre blockquote legend output".split(" "));
  const featureFalse="(ladybyte-unknown-feature: yes)";

  // Strict feature grammar only. Normal stylesheet rules retain their
  // existing forgiving :is()/ :where() behavior. Keep the vocabulary and
  // bounds in sync with bundle.py and the shared native selector matcher.
  function strictFeatureSelector(parts,listAllowed=false,relative=false,depth=0,inHas=false) {
    if(depth>16||featureRaw(parts).length>65536)throw Error("Selector feature nesting or size limit");
    let i=0,compounds=0,arms=0;
    const canonical=[];
    const kind=()=>parts[i]?.kind||"end";
    const take=()=>{const t=parts[i++];canonical.push(t.raw);return t;};
    const skip=(commentsOnly=false)=>{
      let space=false;
      while(kind()==="comment"||(!commentsOnly&&kind()==="space")) {
        space||=kind()==="space";
        if(kind()==="space")take();else ++i;
      }
      return space;
    };
    const ident=()=>{
      if(kind()!=="name"||!featureIdent.test(parts[i].raw))throw Error("Expected selector identifier");
      return take().raw.toLowerCase();
    };
    const argument=()=>{
      if(kind()!=="(")throw Error("Expected selector function argument");
      const end=featureClose(parts,i);
      const inner=parts.slice(i+1,end);i=end+1;return inner;
    };
    const attr=()=>{
      take();skip();ident();skip();
      if(kind()!=="]") {
        if(["~","|","^","$","*"].includes(kind()))take();
        if(kind()!=="=")throw Error("Invalid selector attribute operator");
        take();skip();
        if(kind()==="string")take();else ident();
        skip();
        if(kind()==="name"){if(!["i","s"].includes(ident()))throw Error("Invalid selector modifier");skip();}
      }
      if(kind()!=="]")throw Error("Expected closing attribute bracket");
      take();
    };
    while(true) {
      skip();
      if(relative&&compounds===0&&[">","+","~"].includes(kind())) {take();skip();}
      let subject=null,present=false,pseudoElement=false,simpleCount=0;
      if(kind()==="name") {
        subject=ident();
        if(!featureTypes.has(subject))throw Error("Unknown Ladybyte selector type");
        present=true;
      } else if(kind()==="*"){take();present=true;}
      skip(true);
      while(["#",".","[",":"].includes(kind())) {
        if(++simpleCount>256)throw Error("Too many simple selectors");
        if(kind()==="#"||kind()===".") {
          const marker=take().kind;if(marker===".")skip(true);ident();
        } else if(kind()==="[")attr();
        else {
          take();skip(true);
          const double=kind()===":";if(double){take();skip(true);}
          const pseudo=ident();
          if(["before","after"].includes(pseudo)||(double&&["placeholder","marker","backdrop"].includes(pseudo))) {
            if(depth||relative)throw Error("Pseudo-element cannot be nested");
            const hosts={placeholder:new Set(["textinput","textarea"]),marker:new Set(["li"]),backdrop:new Set(["dialog"])}[pseudo]||featureGeneratedHosts;
            if(subject!==null&&!hosts.has(subject))throw Error("Unsupported pseudo-element host");
            pseudoElement=true;break;
          }
          if(double)throw Error("Unsupported pseudo-element");
          if(["is","where","not","has"].includes(pseudo)) {
            if(pseudo==="has"&&inHas)throw Error("Nested :has()");
            canonical.push("("+strictFeatureSelector(argument(),true,pseudo==="has",depth+1,inHas||pseudo==="has")+")");
          } else if(pseudo==="lang") {
            const arg=argument();
            if(arg.some(t=>t.kind==="name"&&!featureIdent.test(t.raw)))throw Error("Invalid language range");
            const raw=featureRaw(arg);projectLanguageRanges(raw);canonical.push("("+raw+")");
          } else if(pseudo==="dir") {
            const arg=argument().filter(t=>!featureTrivia(t));
            if(arg.length!==1||arg[0].kind!=="name"||!["ltr","rtl"].includes(arg[0].raw.toLowerCase()))
              throw Error("Invalid direction query");
            canonical.push("("+arg[0].raw+")");
          } else if(structuralNames.has(pseudo)&&pseudo.startsWith("nth-")) {
            let arg=argument(),filter="";
            const of=arg.findIndex(t=>t.kind==="name"&&t.raw.toLowerCase()==="of");
            if(of>=0) {
              if(!["nth-child","nth-last-child"].includes(pseudo))throw Error("Unexpected nth filter");
              filter=" of "+strictFeatureSelector(arg.slice(of+1),true,false,depth+1,inHas);
              arg=arg.slice(0,of);
            }
            let formula="";
            for(const t of arg)formula+=t.kind==="comment"?(formula.trim()==="+"?"":" "):t.raw;
            formula=formula.trim();
            if(!anPlusB.test(formula)||[...formula.matchAll(/[+-]?\s*\d+/g)].some(t=>{
              const n=Number(t[0].replace(/\s/g,""));return n<-(2**31)||n>=2**31;
            }))throw Error("Invalid nth formula");
            canonical.push("("+formula+filter+")");
          } else if((!featurePseudos.has(pseudo)&&!structuralNames.has(pseudo))||kind()==="(")
            throw Error("Unsupported selector pseudo-class");
        }
        present=true;skip(true);
      }
      if(!present&&!pseudoElement)throw Error("Empty selector compound");
      const space=skip();
      if(++compounds>64)throw Error("Too many selector compounds");
      if(kind()==="end"||kind()===",") {
        if(++arms>256)throw Error("Too many selector arms");
        if(kind()==="end")return canonical.join("").trim();
        if(!listAllowed)throw Error("Expected one complex selector");
        take();compounds=0;
      } else if(pseudoElement)throw Error("Terminal pseudo-element expected");
      else if([">","+","~"].includes(kind()))take();
      else if(!space)throw Error("Expected selector combinator");
    }
  }

  function projectRuntimeSelectorQuery(parts) {
    try {
      const selector=strictFeatureSelector(parts);
      const projected=projectRuntimeSelector(projectRuntimeAttributes(selector));
      if(projected.length>1024*1024)return featureFalse;
      // The logical Body host can introduce alternative top-level arms.
      // Test each one, never put a list in the single-selector function.
      const tokens=featureTokens(projected),arms=[];
      let start=0;
      for(let i=0;i<=tokens.length;++i) {
        const kind=tokens[i]?.kind||"end";
        if(Object.hasOwn(featureClosers,kind))i=featureClose(tokens,i);
        else if(kind===","||kind==="end"){
          const arm=featureRaw(tokens.slice(start,i)).trim();
          if(!arm||!CSS.supports("selector("+arm+")"))return featureFalse;
          arms.push("selector("+arm+")");start=i+1;
        }
      }
      return arms.length===1?arms[0]:"("+arms.join(" and ")+")";
    } catch(_) {return featureFalse;}
  }

  function projectRuntimeFeatureCondition(parts,depth=0) {
    if(depth>64)throw Error("Runtime feature condition nesting limit");
    const out=[];
    for(let i=0;i<parts.length;++i) {
      const t=parts[i];
      if(t.kind==="name"&&parts[i+1]?.kind==="(") {
        const end=featureClose(parts,i+1);
        out.push(t.raw.toLowerCase()==="selector"?projectRuntimeSelectorQuery(parts.slice(i+2,end)):
          featureRaw(parts.slice(i,end+1)));
        i=end;
      } else if(t.kind==="(") {
        const end=featureClose(parts,i),inner=parts.slice(i+1,end),visible=inner.filter(t=>!featureTrivia(t));
        const declaration=visible[0]?.kind==="name"&&visible[1]?.kind===":";
        out.push("("+(declaration?featureRaw(inner):projectRuntimeFeatureCondition(inner,depth+1))+")");
        i=end;
      } else out.push(t.raw);
    }
    return out.join("");
  }

  // Locate actual rule preludes without touching declaration data, strings,
  // comments or unknown function operands. Keep the original attribute
  // projection's brace depth while replacing each prelude.
  function runtimeFeaturePreludes(source) {
    const result=new Map(),parts=featureTokens(source);
    let atStart=true,valueBlock=false;
    for(let i=0;i<parts.length;++i) {
      const t=parts[i];
      if(featureTrivia(t))continue;
      if(atStart&&t.kind==="@"&&parts[i+1]?.kind==="name"&&parts[i+1].raw.toLowerCase()==="supports") {
        let end=i+2;
        for(;end<parts.length;++end) {
          const kind=parts[end].kind;
          if(kind==="{"||kind===";"||kind==="}")break;
          if(kind==="("||kind==="[")end=featureClose(parts,end);
        }
        if(parts[end]?.kind!=="{")throw Error("Expected runtime feature block");
        const condition=projectRuntimeFeatureCondition(parts.slice(i+2,end));
        result.set(t.start,{end:parts[end].start,text:"@supports "+condition.trim()});
        i=end-1;atStart=false;continue;
      }
      if(atStart) {
        let j=i+1;while(parts[j]&&featureTrivia(parts[j]))++j;
        valueBlock=t.kind==="name"&&(t.raw.startsWith("--")||t.raw.toLowerCase()==="initial-value")&&parts[j]?.kind===":";
      }
      if(t.kind==="("||t.kind==="["||(t.kind==="{"&&valueBlock)){
        i=featureClose(parts,i);atStart=false;continue;
      }
      atStart=["{","}",";"].includes(t.kind);
      if(atStart)valueBlock=false;
    }
    return result;
  }

  function validateRuntimeScopeStyle(source, scoped) {
    if(source.length>1024*1024||/[\\\0]/.test(source))throw Error("Invalid or oversized runtime stylesheet");
    let clean="",quote="";
    for(let i=0;i<source.length;++i) {
      const c=source[i];
      if(!quote&&source.startsWith("/*",i)) {
        const end=source.indexOf("*/",i+2);
        if(end<0)throw Error("Unterminated CSS comment");
        i=end+1;continue;
      }
      if(c==="@"&&(quote||!(/^@(?:scope|media|supports)(?=$|[\s({]|\/\*)/i.test(source.slice(i))||
        !scoped&&/^@(?:layer(?=$|[\s{;]|\/\*)|property(?=$|\s|\/\*))/i.test(source.slice(i)))))
        throw Error("Use a packaged stylesheet for resource CSS");
      if(c==="'"||c==='"'){if(!quote)quote=c;else if(quote===c)quote="";}
      if(!/\s/.test(c))clean+=c.toLowerCase();
    }
    if(/(?:url|src|image-set|image|paint|element)\(/.test(clean))
      throw Error("Use a packaged stylesheet for resource CSS");
  }

  function runtimeStyle(text, scoped = false) {
    validateRuntimeScopeStyle(text,scoped);
    const sheet = new CSSStyleSheet();
    sheet.replaceSync(projectRuntimeAttributes(text,true));
    if (text.trim() && !sheet.cssRules.length) throw Error("Invalid document stylesheet");
    let remaining=8*1024*1024;
    const output=[];
    const charge=(text)=>{
      remaining-=text.length;
      if(remaining<0)throw Error("Runtime CSS nesting expansion limit");
      return text;
    };
    const guard=authoredScope=>scoped?(authoredScope?COMPONENT_SCOPE_GUARD:true):false;
    const project=(selector,authoredScope,relative=false)=>projectRuntimeSelector(
      projectRuntimeAttributes(selector),guard(authoredScope),authoredScope,relative);
    const emit=(selector,style,out,authoredScope)=>{
      out.push(charge(project(authoredScope?runtimeScopeSelector(selector,true):selector,authoredScope,authoredScope)+" {"+style.cssText+"}"));
    };
    const visit=(rule,parent=null,depth=0,out=output,authoredScope=false,styleDepth=0)=>{
      if(depth>128)throw Error("Runtime CSS grouping exceeds 128 levels");
      if(styleDepth>16)throw Error("Runtime CSS nesting exceeds 16 levels");
      if(rule instanceof CSSStyleRule) {
        const selector=runtimeNestedSelector(rule.selectorText,parent,authoredScope);
        emit(selector,rule.style,out,authoredScope);
        for(const child of rule.cssRules||[])visit(child,selector,depth+1,out,authoredScope,styleDepth+1);
      } else if(typeof CSSScopeRule!=="undefined"&&rule instanceof CSSScopeRule) {
        let start=rule.start===null?(parent||(scoped||authoredScope?":scope":":root")):
          runtimeNestedSelector(rule.start,parent,authoredScope);
        if(rule.start!==null&&authoredScope)start=runtimeScopeSelector(start,true);
        let startText=project(start,true,authoredScope);
        if(scoped&&!authoredScope&&rule.start!==null)startText=":is("+startText+"):where(:scope, :scope *)";
        const limit=rule.end===null?null:runtimeScopeSelector(runtimeNestedSelector(rule.end,null,true),true);
        const header="@scope ("+startText+")"+(limit===null?"":" to ("+project(limit,true,true)+")");
        const inner=[];
        for(const child of rule.cssRules)visit(child,null,depth+1,inner,true);
        out.push(charge(header+"{")+inner.join("\n")+"}");
      } else if(typeof CSSMediaRule!=="undefined"&&rule instanceof CSSMediaRule) {
        const inner=[];
        for(const child of rule.cssRules)visit(child,parent,depth+1,inner,authoredScope,styleDepth);
        out.push(charge("@media"+(rule.conditionText?" "+rule.conditionText:"")+"{")+inner.join("\n")+"}");
      } else if(typeof CSSSupportsRule!=="undefined"&&rule instanceof CSSSupportsRule) {
        // The entire source already passed the resource-free policy. A
        // false feature branch cannot activate rules or establish layer
        // order, and its unsupported selectors need no projection.
        if(!CSS.supports(rule.conditionText))return;
        const inner=[];
        for(const child of rule.cssRules)visit(child,parent,depth+1,inner,authoredScope,styleDepth);
        out.push(charge("@supports "+rule.conditionText+"{")+inner.join("\n")+"}");
      } else if(!scoped&&typeof CSSLayerBlockRule!=="undefined"&&rule instanceof CSSLayerBlockRule) {
        const inner=[];
        for(const child of rule.cssRules)visit(child,parent,depth+1,inner,authoredScope,styleDepth);
        out.push(charge("@layer"+(rule.name?" "+rule.name:"")+"{")+inner.join("\n")+"}");
      } else if(!scoped&&((typeof CSSLayerStatementRule!=="undefined"&&rule instanceof CSSLayerStatementRule)||
          (typeof CSSPropertyRule!=="undefined"&&rule instanceof CSSPropertyRule))) {
        // CSSOM serializes the name/descriptor block, not widget selectors.
        out.push(charge(rule.cssText));
      } else if((parent!==null||authoredScope)&&typeof CSSNestedDeclarations!=="undefined"&&rule instanceof CSSNestedDeclarations) {
        // Preserve the exact parent's specificity; unqualified scope
        // declarations match the actual scope root with zero specificity.
        emit(parent||":where(:scope)",rule.style,out,authoredScope);
      } else throw Error("Use a packaged stylesheet for runtime CSS at-rules");
    };
    for(const rule of sheet.cssRules)visit(rule);
    return output.join("\n");
  }

  function commitHead() {
    if (!pendingHead) throw Error("No pending document head");
    if (documentHeadOwner && documentHeadOwner !== prefix)
      throw Error("A different Ladybyte instance owns the document head");
    const nodes = [];
    let title;
    for (const [op, text] of pendingHead) {
      if (op === "headTitle") { title = text; continue; }
      if (op === "headMeta") {
        const split = text.indexOf("\n");
        const meta = document.createElement("meta");
        meta.name = text.slice(0, split);
        meta.content = text.slice(split + 1);
        nodes.push(meta);
      } else if (op === "headIcon") {
        if (!Object.hasOwn(bundle.images, text)) throw Error("Unknown document icon " + text);
        const link = document.createElement("link");
        link.rel = "icon";
        link.href = bundle.images[text];
        nodes.push(link);
      } else {
        const style = document.createElement("style");
        if (op === "headLink") {
          if (!Object.hasOwn(bundle.css, text)) throw Error("Unknown document stylesheet " + text);
          style.textContent = bundle.css[text];
          style.dataset.lbLink = text;
        } else style.textContent = runtimeStyle(text);
        nodes.push(style);
      }
    }
    clearHead();
    previousTitle = document.title;
    documentHeadOwner = prefix;
    headNodes = nodes;
    for (const node of nodes) {
      document.head.append(node);
      if (node.tagName === "STYLE") {annotateDirectionRules(node.sheet.cssRules);registerLanguageRanges(node.textContent);}
    }
    if (title !== undefined) document.title = title;
  }

  function apply(id, op, text, n) {
    const el = elements.get(id);
    switch (op) {
      case "create": return create(id, n);
      case "startupProgress": updateStartupSplash(n,text); break;
      case "error": return error(status.role === "alert" ? status.textContent : text);
      case "headBegin": pendingHead = []; break;
      case "headTitle": case "headMeta": case "headIcon": case "headLink": case "headStyle":
        if (!pendingHead) throw Error("No pending document head");
        pendingHead.push([op, text]);
        break;
      case "headCommit": commitHead(); break;
      case "language": {
        if(id) {
          if(n) {el.setAttribute("lang",text);el.setAttribute("data-lb-a-lang",text);}
          else {el.removeAttribute("lang");el.removeAttribute("data-lb-a-lang");}
        } else {
          contextLanguage=n?text:undefined;
          if(!n&&!documentWindow?.hasAttribute("lang")) {
            if(originalLanguage===null)directionRoot.removeAttribute("lang");
            else directionRoot.setAttribute("lang",originalLanguage);
          }
          refreshDocumentLanguage();
        }
        break;
      }
      case "direction": {
        const target = id ? el : directionRoot;
        if (id) {
          if (text) { target.setAttribute("data-lb-direction", text);target.setAttribute("data-lb-a-dir",text); }
          else { target.removeAttribute("data-lb-direction");target.removeAttribute("data-lb-a-dir"); }
        }
        if (text) target.setAttribute("dir", text);
        else if (target.hasAttribute("data-lb-auto-text")) target.dir = "auto";
        else target.removeAttribute("dir");
        if (id) updateAutoText(target);
        else contextDirection=text==="rtl"?"rtl":"ltr";
        refreshSemanticDirection(id?el:root);
        break;
      }
      case "reset":
        for(const [id,o] of overlays){o.requested=false;syncOverlay(id,o);}
        overlays.clear();overlayOrder.length=0;
        richPending.clear();
        clearHead();
        clearDocumentWindow();
        languageRanges.clear();
        for(const node of [directionRoot,root,document.body]) {node.removeAttribute("data-lb-lang-match");node.removeAttribute("data-lb-semantic-dir");}
        contextLanguage=undefined;
        contextDirection=originalDirection==="rtl"?"rtl":"ltr";
        directionSelectors=false;
        if(originalLanguage===null)directionRoot.removeAttribute("lang");
        else directionRoot.setAttribute("lang",originalLanguage);
        if (originalDirection === null) directionRoot.removeAttribute("dir");
        else directionRoot.setAttribute("dir", originalDirection);
        theme("");
        for (const {style} of styles.values()) style.remove();
        styles.clear();ownedComponentScopes.clear();nextStyleToken=0;
        status.role = "status";
        status.textContent = "";
        scopedSheets.length = 0;
        authoredChildren.clear();authoredParent.clear();authoredText.clear();
        break;
      case "canvasInvalidate": queueCanvas(id); break;
      case "canvasLayout": queueCanvas(id,true); break;
      case "canvasNaturalWidth": canvasViews.get(id).naturalWidth=n; break;
      case "canvasNaturalHeight": canvasViews.get(id).naturalHeight=n; break;
      case "canvasFrame": playbackCanvas(id,text); break;
      case "canvasCapture": captureCanvasPointer(id); break;
      case "canvasRelease": {const v=canvasViews.get(id);if(v.pointer!==null&&el.hasPointerCapture(v.pointer))el.releasePointerCapture(v.pointer);break;}
      case "theme": theme(text); break;
      case "start":
        for (const uri of bundle.global) sheet([uri], false);
        break;
      case "remove":
        releaseComponentScope(id);
        forgetPicture(id);
        if(canvasViews.has(id)){const v=canvasViews.get(id);v.observer.disconnect();cancelAnimationFrame(v.frame);v.pointer=null;canvasViews.delete(id);}
        if(overlays.has(id)){const o=overlays.get(id);o.requested=false;syncOverlay(id,o);overlays.delete(id);removeOrder(id);}
        if (el === documentWindow) clearDocumentWindow();
        if (el === documentBody) clearDocumentBody();
        pendingFileSelections.delete(id);
        el.oncancel=null;
        el.onclick = el.oninput = el.onchange = el.onsubmit = el.onreset = null;
        el.onbeforeinput = el.oncompositionstart = el.oncompositionend = el.onkeydown = null;
        el.oncopy = el.oncut = null;
        editors.delete(el);
        pendingOptions.delete(el);
        suggestions.get(el)?.remove();
        suggestions.delete(el);
        pendingSuggestions.delete(el);
        richPending.delete(el);
        const spin = spinners.get(el);
        if (spin) {
          spin.input.onkeydown = spin.input.onfocus = spin.input.onblur = spin.input.oninput = spin.input.onpointerdown = null;
          spin.input.removeEventListener("compositionstart",spin.compositionStart);
          spin.input.removeEventListener("compositionend",spin.compositionEnd);
          for (const button of spin.buttons) button.onclick = button.onpointerdown = null;
          spinners.delete(el);
        }
        trackPlacement(el,null);authoredChildren.delete(el);authoredText.delete(el);
        bodyChildren.delete(el);
        const formerParent=el.parentElement;
        el.remove();
        if (formerParent?.matches("colgroup") && !formerParent.children.length) {
          const declared=Number(formerParent.dataset.lbColumnSpan||1);
          if (declared!==1) formerParent.span=declared;
        }
        elements.delete(id);
        break;
      case "place": {
        const logicalParent = elements.get(Number(text));
        if (el.dataset.lb === "Window") {
          if (logicalParent !== root) throw Error("Window must be the document root");
          projectDocumentWindow(el);
          trackPlacement(el,root);
          break;
        }
        if (el.dataset.lb === "Body") {
          if (logicalParent.dataset.lb !== "Window" || n !== 0 ||
            (logicalParent.firstElementChild && logicalParent.firstElementChild !== el))
            throw Error("Body must be the sole direct child of Window");
        } else if (logicalParent.dataset.lb === "Window") {
          throw Error("Window only accepts Body");
        }
        const p = logicalParent.dataset.lb, childKind = el.dataset.lb;
        if (childKind === "Legend" && (p !== "Fieldset" || n !== 0))
          throw Error("Legend must be first in a Fieldset");
        if ((childKind === "Form" || el.querySelector("form")) && logicalParent.closest("form"))
          throw Error("Nested forms are not supported");
        const list = ["Ul","Ol","ListMenu"].includes(p);
        if ((list && childKind !== "Li") || (childKind === "Li" && !list)
          || (p === "Dl" && !["Dt","Dd"].includes(childKind))
          || (["Dt","Dd"].includes(childKind) && p !== "Dl"))
          throw Error("Invalid semantic list member");
        const tableSections = ["Thead","Tbody","Tfoot"];
        const tableCells = ["Th","Td"];
        const tableMembers = ["Caption","Colgroup","Col","Tr",...tableSections,...tableCells];
        const allowed = p === "Table" ? ["Caption","Colgroup","Tr",...tableSections].includes(childKind)
          : p === "Colgroup" ? childKind === "Col"
          : p === "Col" ? false
          : tableSections.includes(p) ? childKind === "Tr"
          : p === "Tr" ? tableCells.includes(childKind)
          : !tableMembers.includes(childKind);
        if (!allowed) throw Error("Invalid semantic table member");
        if (childKind==="Summary" && (p!=="Details" || n!==0)) throw Error("Summary must be first");
        const parent = logicalParent === documentBody ? root : logicalParent;
        const peers = logicalParent === documentBody
          ? [...root.children].filter(child => bodyChildren.has(child))
          : [...parent.children];
        if (logicalParent === documentBody) bodyChildren.add(el);
        else bodyChildren.delete(el);
        if(el.parentElement===parent&&peers[n]===el){trackPlacement(el,logicalParent,n);break;}
        // Placement uses final sibling indices, including moves towards the end.
        const before = peers.filter(child => child !== el)[n] || null;
        const priorGroup=el.parentElement?.matches("colgroup") ? el.parentElement : null;
        if (el.isConnected && parent.isConnected && parent.moveBefore) parent.moveBefore(el, before);
        else {
          const focus = document.activeElement;
          const restore = el.contains(focus);
          parent.insertBefore(el, before);
          if (restore) focus.focus({preventScroll:true});
        }
        if (logicalParent === documentWindow) projectDocumentWindow(documentWindow);
        trackPlacement(el,logicalParent,n);
        if (logicalParent.matches("colgroup") && logicalParent.children.length) logicalParent.removeAttribute("span");
        if (priorGroup && !priorGroup.children.length) {
          const declared=Number(priorGroup.dataset.lbColumnSpan||1);
          if (declared!==1) priorGroup.span=declared;
        }
        break;
      }
      case "richBegin":
        if (!inlineOwners.has(el?.dataset.lb)) throw Error("Invalid inline text owner");
        richPending.set(el, [document.createDocumentFragment()]);
        break;
      case "richOpen": {
        const stack = richStack(el);
        if (!inlineTags.has(text) || stack.length > 256 || ["br","wbr"].includes(stack.at(-1).localName))
          throw Error("Invalid inline element");
        const parent = stack.at(-1).localName;
        const inRuby = stack.some(n => n.localName === "ruby");
        if ((["rt","rp"].includes(text) && parent !== "ruby") ||
            (inRuby && ["ruby","br","wbr","a"].includes(text)))
          throw Error("Invalid ruby nesting");
        if (text === "a" && stack.some(node => node.localName === "a")) throw Error("Nested anchor");
        const node = document.createElement(text);
        node.setAttribute("data-lb-inline", "");
        stack.at(-1).append(node);
        stack.push(node);
        break;
      }
      case "richAttr": {
        const stack = richStack(el), cut = text.indexOf("\n");
        if (stack.length < 2 || cut < 1) throw Error("Invalid inline attribute");
        const name=text.slice(0,cut),value=text.slice(cut+1);
        richAttribute(stack.at(-1),name,value);
        if(name==="dir")stack.at(-1).setAttribute("data-lb-a-"+name,value);
        break;
      }
      case "richText": {
        const stack = richStack(el);
        const parent = stack.at(-1);
        if (["br","wbr"].includes(parent.localName)) throw Error("Void inline element");
        if (stack.some(n => n.localName === "ruby") && /[\r\n]/.test(text))
          throw Error("Ruby requires single-line phrasing content");
        parent.append(document.createTextNode(text));
        break;
      }
      case "richClose": {
        const stack = richStack(el);
        if (stack.length < 2) throw Error("Invalid inline close");
        if (stack.at(-1).localName === "bdo" && !stack.at(-1).hasAttribute("dir")) throw Error("Bdo requires dir");
        if (stack.at(-1).localName === "ruby") validateRuby(stack.at(-1));
        const node = stack.at(-1);
        if (node.localName === "a" && (!node.hasAttribute("href") || !node.textContent.trim()))
          throw Error("Inline anchor requires href and visible text");
        stack.pop();
        break;
      }
      case "richCommit": {
        const stack = richStack(el);
        if (stack.length !== 1) throw Error("Incomplete inline text");
        const previous = [...el.querySelectorAll("a[href]")];
        const focusedIndex = previous.indexOf(document.activeElement);
        const focusedHref = focusedIndex >= 0 ? previous[focusedIndex].getAttribute("href") : null;
        const links = [...stack[0].querySelectorAll("a[href]")];
        for (let index = 0; index < links.length; ++index) {
          const anchor = links[index];
          anchor.onclick = event => {
            event.preventDefault();
            event.stopPropagation();
            if (el.contains(anchor)) notify(id, 10, index);
          };
          // Do not bypass the host callback with browser context-menu or
          // secondary-button navigation.
          anchor.onauxclick = anchor.oncontextmenu = anchor.ondragstart = event => event.preventDefault();
        }
        const content=[...stack[0].childNodes].some(child=>child.nodeType!==Node.TEXT_NODE||child.data.length);
        el.replaceChildren(stack[0]);
        trackText(el,content);
        if (focusedIndex >= 0 && links[focusedIndex]?.getAttribute("href") === focusedHref
          && interactive(id)) links[focusedIndex].focus({preventScroll:true});
        richPending.delete(el);
        richMounted.add(el);
        updateAutoText(el);
        break;
      }
      case "fileAccept": el.accept=text; break;
      case "fileMultiple": el.multiple=!!n; break;
      case "fileClear": ++el.lbFileGeneration; el.value=""; pendingFileSelections.delete(id); break;
      case "fileChoose":
        if (interactive(id)) {
          try { el.lbFileOpenGeneration=el.lbFileGeneration; el.showPicker(); }
          catch (_) { pendingFileSelections.set(id,"unavailable"); notify(id,19,0); }
        }
        break;
      case "text":
        if (el.dataset.lb==="FileInput" || el.dataset.lb==="Picture") break;
        // Internal choice/stepper content comes from their own models, not
        // Element text. The passive separator does not render text.
        if (el.dataset.lb === "ComboBox" || el.dataset.lb === "Select"
          || ["Separator", "Hr", "Br", "Window", "Body"].includes(el.dataset.lb) || spinners.has(el)) break;
        // Text on a container is independent of its element children.
        if (el.dataset.lb === "Panel" || el.dataset.lb === "Toolbar" || el.hasAttribute("data-lb-container")) {
          const first = el.firstChild;
          if (first?.nodeType === Node.TEXT_NODE) {
            if (text) first.data = text; else first.remove();
          } else if (text) {
            el.insertBefore(document.createTextNode(text), first);
          }
        } else if (richMounted.has(el) || el.textContent !== text) el.textContent = text;
        richMounted.delete(el);
        richPending.delete(el);
        trackText(el,structuralText(el.dataset.lb)&&text.length>0);
        updateAutoText(el);
        break;
      case "classes": if(text)el.className=text;else el.removeAttribute("class");break;
      case "dataAttributes":setWidgetDataAttributes(el,text);break;
      case "name": {
        const spin = spinners.get(el);
        if (spin) spin.input.setAttribute("aria-label", text || "Value");
        else if (text) el.setAttribute("aria-label", text);
        else el.removeAttribute("aria-label");
        break;
      }
      case "id": if (text) el.id = text; else el.removeAttribute("id"); break;
      case "columnSpan":
        if (!Number.isInteger(n) || n < 1 || n > 1000) throw Error("Invalid table span");
        if (el.matches("th,td")) el.colSpan=n;
        else if (el.matches("col")) el.span=n;
        else if (el.matches("colgroup")) {
          el.dataset.lbColumnSpan=String(n);
          if (!el.children.length && n!==1) el.span=n; else el.removeAttribute("span");
        }
        else throw Error("Span requires a table cell or column");
        break;
      case "headerScope":
        if (el.tagName !== "TH" || !["","row","col","rowgroup","colgroup"].includes(text)) throw Error("Invalid table header scope");
        if (text) el.scope=text; else el.removeAttribute("scope");
        break;
      case "formName": if (text) el.setAttribute("name", text); else el.removeAttribute("name"); break;
      case "labelFor": if (text) el.htmlFor = text; else el.removeAttribute("for"); break;
      case "buttonRole": {
        const previous=el.type;
        el.type=["button","submit","reset"][n]||"button";
        if(previous!==el.type&&(previous==="submit"||el.type==="submit"))refreshFormDefault(authoredForm(el));
        break;
      }
      case "radioGroup":
        if((radioGroups.get(el)||"")!==text){
          radioGroups.set(el,text);
          refreshRadioPeers(authoredParent.get(el),el);
        }
        break;
      case "formFocus": (spinners.get(el)?.input || el).focus({preventScroll:true}); break;
      case "disclosureOpen": {
        if (el.tagName!=="DETAILS") throw Error("Expected details");
        const summary=el.firstElementChild;
        const focus=document.activeElement;
        if(!n && focus && el.contains(focus) && !summary?.contains(focus)) {
          if(summary?.tagName==="SUMMARY") summary.focus({preventScroll:true}); else focus.blur();
        }
        el.dataset.lbDisclosureOpen=n?"1":"0";
        el.toggleAttribute("data-lb-a-open",!!n);
        el.open=Boolean(n); queueOverlays();
        break;
      }
      case "overlayOptions": {
        const o=overlays.get(id);if(!o)throw Error("Expected an overlay");
        o.values=text.split(" ").map(Number);
        if(o.values.length<24||o.values.some(v=>!Number.isFinite(v)))throw Error("Invalid overlay options");
        queueOverlays();break;
      }
      case "overlayRefresh": queueOverlays(); break;
      case "overlayRaise": {
        const o=overlays.get(id);
        if(o?.presented&&!o.modal){ if(el.matches(":popover-open")){el.hidePopover();el.showPopover();}removeOrder(id);overlayOrder.push(id); }
        break;
      }
      case "visible": {
        el.toggleAttribute("data-lb-a-hidden",!n);
        const o=overlays.get(id);
        if(o){o.requested=!!n;if(el.tagName==="DIALOG")el.toggleAttribute("data-lb-a-open",!!n);if(!n)syncOverlay(id,o);else queueOverlays();}
        else {el.hidden=!n;queueOverlays();}
        break;
      }
      case "checked": {
        const changed=el.hasAttribute("data-lb-a-checked")!==!!n;
        el.toggleAttribute("data-lb-a-checked",!!n);
        el.setAttribute("aria-checked",el.dataset.lb==="CheckBox"&&el.hasAttribute("data-lb-indeterminate")?"mixed":n?"true":"false");
        if(changed&&el.dataset.lb==="RadioButton")refreshRadioPeers(authoredParent.get(el),el);
        break;
      }
      case "defaultChecked":
        if(el.dataset.lb!=="CheckBox"&&el.dataset.lb!=="RadioButton")throw Error("Expected CheckBox or RadioButton");
        el.toggleAttribute("data-lb-default",!!n);
        break;
      case "indeterminate":
        if(el.dataset.lb==="ProgressBar") {
          el.toggleAttribute("data-lb-indeterminate",!!n);
          if(n)el.removeAttribute("value");
          else el.setAttribute("value",String(el.lbProgressValue));
          break;
        }
        if(el.dataset.lb!=="CheckBox")throw Error("Expected CheckBox or ProgressBar");
        el.toggleAttribute("data-lb-indeterminate",!!n);
        el.setAttribute("aria-checked",n?"mixed":el.hasAttribute("data-lb-a-checked")?"true":"false");
        break;
      case "suggestionsBegin": pendingSuggestions.set(el, document.createElement("datalist")); break;
      case "suggestion": {
        const option = document.createElement("option");
        option.value = text;
        option.disabled = !!n;
        pendingSuggestions.get(el).append(option);
        break;
      }
      case "suggestionLabel": pendingSuggestions.get(el).lastElementChild.label = text; break;
      case "suggestionsCommit": {
        const list = pendingSuggestions.get(el);
        suggestions.get(el)?.remove();
        suggestions.delete(el);
        pendingSuggestions.delete(el);
        if (list.childElementCount) {
          do { list.id = "lb-datalist-" + (++nextDatalistId); } while (document.getElementById(list.id));
          document.body.append(list);
          suggestions.set(el, list);
        }
        refreshDatalist(el);
        break;
      }
      case "optionsBegin": pendingOptions.set(el, {root:document.createDocumentFragment(), group:null, last:null}); break;
      case "optionsGroup": {
        const p = pendingOptions.get(el);
        const group = document.createElement("optgroup");
        group.label = text;
        group.disabled = !!n;
        p.root.append(group);
        p.group = group;
        break;
      }
      case "optionsGroupEnd": pendingOptions.get(el).group = null; break;
      case "option": {
        const p = pendingOptions.get(el);
        const option = document.createElement("option");
        option.textContent = text;
        option.disabled = !!n;
        (p.group || p.root).append(option);
        p.last = option;
        break;
      }
      case "optionValue": pendingOptions.get(el).last.value = text; break;
      case "optionsCommit": {
        el.replaceChildren(pendingOptions.get(el).root);
        pendingOptions.delete(el);
        el.selectedIndex = n;
        break;
      }
      case "selectedIndex": if (el.selectedIndex !== n) el.selectedIndex = n; break;
      case "enabled": {
        const changed=el.hasAttribute("data-lb-a-disabled")===!!n;
        el.toggleAttribute("data-lb-a-disabled",!n);
        el.inert = !n;
        if ("disabled" in el) el.disabled = !n;
        if (spinners.has(el)) {
          const spin = spinners.get(el);
          spin.input.disabled = !n;
          for (const button of spin.buttons) button.disabled = !n;
          if (!n) restoreSpin(spin);
        }
        if(changed) {
          refreshValidityAncestors(el);
          refreshValiditySubtree(el);
        }
        break;
      }
      case "alt": (pictures.get(id)?.img ?? el).alt = text; break;
      case "pictureSources": projectPicture(id,text); break;
      case "source":
        if (!text) el.removeAttribute("src");
        else if (Object.hasOwn(bundle.images, text)) {
          const url = bundle.images[text];
          if (el.getAttribute("src") !== url) el.src = url;
        } else throw Error("Unknown image " + text);
        break;
      case "imageFit":
        el.style.setProperty("--lb-image-fit", ["none","fill","contain","cover"][n]);
        break;
      case "min": case "max": case "step": case "value": {
        const spin = spinners.get(el);
        if (spin) {
          if (op === "min" || op === "max") {
            spin.input.setAttribute("aria-value" + op, n);
            if(op==="min")spin.minimum=n;else spin.maximum=n;
            refreshSpinRangeState(spin);
          }
          if (op === "value" && spin.value !== n) {
            spin.value = n;
            spin.input.setAttribute("aria-valuenow", n);
            restoreSpin(spin);
          }
        } else if (el.dataset.lb==="ProgressBar" && op==="value") {
          el.lbProgressValue=n;
          // Keep the stored fraction independent of explicit unknown mode.
          if(!el.hasAttribute("data-lb-indeterminate"))el.setAttribute("value",String(n));
        } else if (String(el[op]) !== String(n)) {
          el[op] = n;
        }
        break;
      }
      case "pickerValue":
        if (el.dataset.lb === "ColorPicker") {
          el.value = "#" + Math.floor(n / 256).toString(16).padStart(6,"0");
        } else if (el.dataset.lb === "DatePicker") {
          const digits = String(n).padStart(8,"0");
          el.value = digits.slice(0,4)+"-"+digits.slice(4,6)+"-"+digits.slice(6,8);
        }
        break;
      case "spinRestore": restoreSpin(spinners.get(el)); break;
      case "separatorAxis":
        el.setAttribute("aria-orientation", n === 0 ? "horizontal" : "vertical");
        break;
      case "textValue":
      case "syncTextValue": {
        const ed = editors.get(el);
        if (op === "syncTextValue" && ed.composing) break;
        if (el.value !== text) {
          el.value = text;
          setEditorSelection(el, el.value.length, el.value.length);
          ed.composing = false;
          ed.snapshot = null;
        }
        updateAutoText(el);
        break;
      }
      case "cancelComposition":
        editors.get(el).composing = false;
        // Restore the last committed value and selection.
      case "restoreTextValue": {
        const ed = editors.get(el);
        const snapshot = ed.snapshot ?? [el.selectionStart, el.selectionEnd, el.selectionDirection];
        if (el.value !== text) el.value = text;
        setEditorSelection(el, Math.min(snapshot[0], text.length), Math.min(snapshot[1], text.length), snapshot[2]);
        ed.snapshot = null;
        updateAutoText(el);
        break;
      }
      case "placeholder": el.placeholder = text; break;
      case "readOnly": {
        const changed=el.hasAttribute("data-lb-a-readonly")!==!!n;
        el.readOnly = !!n; el.toggleAttribute("data-lb-a-readonly",!!n);
        if(changed)refreshValidityAncestors(el);
        break;
      }
      case "inputKind":
        if (!["text","search","email","url","tel","date","time","month","week","datetime-local"].includes(text))
          throw Error("Unknown text input kind");
        editors.get(el).kind = text;
        setEditorKind(el);
        refreshDatalist(el);
        updateAutoText(el);
        break;
      case "validationInteracted":
        if(!editors.has(el))throw Error("Invalid editor interaction state");
        el.toggleAttribute("data-lb-validation-interacted",!!n);
        break;
      case "validationState": {
        const states=["none","unknown","valid","invalid"];
        if(!editors.has(el)||!states[n])throw Error("Invalid editor validation state");
        if(el.dataset.lbValidation!==states[n]) {
          el.dataset.lbValidation=states[n];
          refreshValidityAncestors(el);
        }
        break;
      }
      case "required": el.required = !!n; el.toggleAttribute("data-lb-a-required",!!n); break;
      case "password":
        editors.get(el).password = !!n;
        setEditorKind(el);
        refreshDatalist(el);
        updateAutoText(el);
        break;
      case "wrap": if (el.tagName === "TEXTAREA") el.wrap = n ? "soft" : "off"; break;
      case "acceptTab": editors.get(el).acceptTab = !!n; break;
      case "acceptEnter": editors.get(el).acceptEnter = !!n; break;
      case "selection": {
        const anchor = selectionIndex(el.value, Number(text));
        const caret = selectionIndex(el.value, n);
        setEditorSelection(el, Math.min(anchor, caret), Math.max(anchor, caret), anchor > caret ? "backward" : "forward");
        break;
      }
      case "expand": el.toggleAttribute("data-expand", !!n); break;
      case "align": if (n !== 3) el.style.alignSelf = ["flex-start","center","flex-end"][n]; break;
      case "minWidth": case "minHeight": case "maxWidth": case "maxHeight":
      case "marginTop": case "marginRight": case "marginBottom": case "marginLeft":
        if (Number.isFinite(n) && (n || op.startsWith("max"))) el.style[op] = n + "px";
        break;
      case "orientation": el.style.setProperty("--lb-orientation", n === 0 ? "row" : "column"); break;
      case "spacing": el.style.setProperty("--lb-spacing", n + "px"); break;
      case "validateRichCss": validateRichCss(text); break;
      case "validateCss": validateCss(text); break;
      case "css":
        validateCss(text);
        if(overlays.has(id))clearProjectedSizes(el,overlays.get(id));
        el.style.cssText = text;
        annotateDirection(el.style);
        updateAutoText(el);
        break;
      case "global": sheet([text], false); break;
      case "boundary": releaseComponentScope(id);el.toggleAttribute("data-boundary", !!n); delete el.dataset.scope; break;
      case "scope": scopedSheets.push(text); break;
      case "scopeInline": scopedSheets.push({inline:text}); break;
      case "finishScope": el.dataset.scope = sheet(scopedSheets.splice(0), true,id); break;
      default: throw Error("Unknown DOM operation");
    }
    if (el === documentWindow) {projectAttributes(el, document.documentElement);refreshDocumentLanguage();}
    if (el === documentBody) projectAttributes(el, document.body);
    if(op==="place"&&el)refreshSemanticDirection(el);
    if(op==="language"&&!id)refreshLanguageMatches();
    else if(["place","language","richCommit"].includes(op)&&el)
      refreshLanguageMatches(el);
    if (op==="place"||op==="css"||op==="text") queueOverlays();
    if(canvasViews.has(id) && ["place","css","visible","enabled","minWidth","minHeight","maxWidth","maxHeight","expand","align"].includes(op))queueCanvas(id,true);
  }
  function interactive(id) {
    const node = elements.get(id);
    if(!node?.isConnected || node.disabled || node.closest("[hidden],[inert]")) return false;
    for(let child=node,parent=node.parentElement;parent;child=parent,parent=parent.parentElement) {
      if(parent.tagName==="DETAILS" && !parent.open && !(child===parent.firstElementChild && child.tagName==="SUMMARY")) return false;
    }
    return true;
  }
  function selectOpen(id) {
    // Native select popups expose :open in newer browsers only.
    try { return elements.get(id)?.matches(":open") ?? false; }
    catch (_) { return false; }
  }
  function readViewport() {
    const style = getComputedStyle(root);
    const inset = name => parseFloat(style.getPropertyValue(name)) || 0;
    return [document.documentElement.clientWidth, document.documentElement.clientHeight,
      inset("--lb-safe-left"), inset("--lb-safe-top"), inset("--lb-safe-right"), inset("--lb-safe-bottom"), window.devicePixelRatio || 1];
  }
  function syncViewport() {
    if (wasm) wasm._lb_viewport(...readViewport());
  }
  let viewportFrame = 0;
  function queueViewport() {
    if (!viewportFrame) viewportFrame = requestAnimationFrame(() => {
      viewportFrame = 0;
      syncViewport();
    });
  }
  return {apply, error, interactive, captureCanvasPointer, textValue, selectOpen, readViewport, takeFileSelection, retainFile, fileMetadata, fileRead, releaseFile: handle=>selectedFileGrants.delete(handle), hasImage: uri => Object.hasOwn(bundle.images, uri), attach(module) {
    wasm = module;
    for(const id of canvasViews.keys())queueCanvas(id,true);
    // Rotation, window resizing and changing browser chrome can change the
    // safe area independently of the layout viewport's dimensions.
    window.addEventListener("resize", queueViewport);
    let densityQuery;
    function watchDensity() {
      densityQuery?.removeEventListener("change",watchDensity);
      densityQuery=matchMedia(`(resolution: ${window.devicePixelRatio || 1}dppx)`);
      densityQuery.addEventListener("change",watchDensity,{once:true});
      queueViewport();
    }
    watchDensity();
    window.visualViewport?.addEventListener("resize", queueViewport);
    const observer = new ResizeObserver(queueViewport);
    observer.observe(document.documentElement);
    observer.observe(root);
    syncViewport();
  }};
}

// The startup surface is outside the retained application tree; it is
// independent of widget focus and LBX reconciliation.
function updateStartupSplash(fraction,message="") {
  const view=document.getElementById("lb-startup");
  if(!view||view.hidden)return;
  const progress=document.getElementById("lb-startup-progress");
  if(progress) {
    if(Number.isFinite(fraction)&&fraction>=0&&fraction<=1)progress.value=fraction;
    else progress.removeAttribute("value");
  }
  if(message)document.getElementById("lb-startup-message").textContent=message;
}
function startSplash() {
  const view=document.getElementById("lb-startup");
  if(!view)return {finish(){},fail(){}};
  const video=document.getElementById("lb-startup-video");
  const poster=document.getElementById("lb-startup-poster");
  const reduced=window.matchMedia("(prefers-reduced-motion: reduce)");
  const stopVideo=()=>{
    if(!video)return;
    video.pause();video.removeAttribute("src");video.load();video.hidden=true;
    if(poster)poster.hidden=false;
  };
  const playVideo=()=>{
    if(!video||reduced.matches){stopVideo();return;}
    video.muted=true;
    video.src=video.dataset.src;
    video.hidden=false;
    video.play().then(()=>{
      if(view.hidden||reduced.matches){stopVideo();return;}
      video.hidden=false;
      if(poster)poster.hidden=true;
    }).catch(stopVideo);
  };
  reduced.addEventListener("change",playVideo);
  playVideo();
  return {
    finish(){reduced.removeEventListener("change",playVideo);stopVideo();view.hidden=true;},
    fail(reason){reduced.removeEventListener("change",playVideo);stopVideo();
      const p=document.getElementById("lb-startup-progress");if(p)p.hidden=true;
      const label=document.getElementById("lb-startup-message");label.setAttribute("role","alert");label.textContent=String(reason);}
  };
}

async function mountLadybyte(root, status) {
  const startup=startSplash();
  try {
    if (!window.CSSScopeRule) throw Error("This browser requires CSS @scope support");
    const response = await fetch("resources.json");
    if (!response.ok) throw Error("Resource manifest unavailable");
    const dom = bridge(root, status, await response.json());
    const module = await Ladybyte({dom, storage:createLadybyteStorage(), onAbort: reason=>{dom.error(reason);startup.fail(reason);}});
    dom.attach(module);
    if(status.role==="alert")startup.fail(status.textContent);
    else requestAnimationFrame(()=>startup.finish());
    return module;
  } catch (e) {
    status.role = "alert";
    status.textContent = String(e);
    startup.fail(e);
    throw e;
  }
}
window.ladybyte = mountLadybyte(document.getElementById("app"), document.querySelector("[role=status]"));
