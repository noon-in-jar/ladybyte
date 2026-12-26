"use strict";

let instance = 0;
function bridge(root, status, bundle) {
  const prefix = "m" + (++instance) + "-";
  const elements = new Map([[0, root]]);
  const styles = new Map();
  const names = ["Panel", "Toolbar", "Label", "Button", "Image", "Slider", "ProgressBar", "Element"];
  const tags = ["div", "div", "span", "button", "img", "input", "progress", "div"];
  let scheduled = false;
  const scopedSheets = [];
  let wasm;

  function error(reason) {
    status.role = "alert";
    status.textContent = String(reason);
    console.error(reason);
  }

  function sheet(uris, scoped) {
    const key = JSON.stringify([scoped, uris]);
    if (!styles.has(key)) {
      const token = prefix + "s" + styles.size;
      const style = document.createElement("style");
      const css = uris.map(uri => {
        if (!Object.hasOwn(bundle.css, uri)) throw Error("Unknown stylesheet " + uri);
        if (scoped && !Object.hasOwn(bundle.scoped, uri))
          throw Error("Move keyframes, font faces and registered properties to a global sheet: " + uri);
        return (scoped ? bundle.scoped : bundle.css)[uri];
      }).join("\n");
      style.textContent = scoped ?
        '@scope ([data-scope~="' + token + '"]) to (:scope [data-boundary]) {' + css + '}' : css;
      document.head.append(style);
      styles.set(key, {token, style});
    }
    return styles.get(key).token;
  }

  function create(id, kind) {
    const node = document.createElement(tags[kind]);
    elements.set(id, node);
    node.dataset.lb = names[kind];
    if (kind === 1) node.role = "toolbar";
    if (kind === 3) node.type = "button";
    if (kind === 5) node.type = "range";
    let lastInput;
    function dispatch(event) {
      if (!wasm || !interactive(id)) return;
      const value = kind === 5 ? node.valueAsNumber : 0;
      if (!Number.isFinite(value) || (kind === 5 && !node.validity.valid)) return;
      // Code 3 commits a preceding input, avoiding a second onChange
      // when the application only supplied the native change callback.
      wasm._lb_event(id, event === 2 && lastInput === value ? 3 : event, value);
      lastInput = event === 1 ? value : undefined;
      if (!scheduled) {
        scheduled = true;
        queueMicrotask(() => { scheduled = false; wasm._lb_flush(); });
      }
    }
    if (kind === 3) node.onclick = () => dispatch(0);
    if (kind === 5) {
      node.oninput = () => dispatch(1);
      node.onchange = () => dispatch(2);
    }
  }

  function validateCss(text) {
    if (/[^a-z0-9#.%:; ,()+/-]|\/\*|(?:url|image-set|src|image|paint|element)\s*\(/i.test(text))
      throw Error("Use a stylesheet for complex CSS or assets");
    for (const declaration of text.split(";")) {
      if (!declaration.trim()) continue;
      const colon = declaration.indexOf(":");
      if (colon < 1 || !CSS.supports(declaration.slice(0,colon).trim(), declaration.slice(colon+1).trim()))
        throw Error("Invalid inline CSS declaration: " + declaration);
    }
  }

  function apply(id, op, text, n) {
    const el = elements.get(id);
    switch (op) {
      case "create": return create(id, n);
      case "error": return error(status.role === "alert" ? status.textContent : text);
      case "reset":
        for (const {style} of styles.values()) style.remove();
        styles.clear();
        status.role = "status";
        status.textContent = "";
        scopedSheets.length = 0;
        break;
      case "start":
        for (const uri of bundle.global) sheet([uri], false);
        break;
      case "remove":
        el.onclick = el.oninput = el.onchange = null;
        el.remove();
        elements.delete(id);
        break;
      case "place": {
        const parent = elements.get(Number(text));
        const before = parent.children[n] || null;
        if (el === before) break;
        if (el.isConnected && parent.isConnected && parent.moveBefore) parent.moveBefore(el, before);
        else {
          const focus = document.activeElement;
          const restore = el.contains(focus);
          parent.insertBefore(el, before);
          if (restore) focus.focus({preventScroll:true});
        }
        break;
      }
      case "text":
        // Text on a container is independent of its element children.
        if (el.dataset.lb === "Panel" || el.dataset.lb === "Toolbar") {
          const first = el.firstChild;
          if (first?.nodeType === Node.TEXT_NODE) {
            if (text) first.data = text; else first.remove();
          } else if (text) {
            el.insertBefore(document.createTextNode(text), first);
          }
        } else if (el.textContent !== text) el.textContent = text;
        break;
      case "classes": if (el.className !== text) el.className = text; break;
      case "name": if (text) el.setAttribute("aria-label", text); else el.removeAttribute("aria-label"); break;
      case "id": if (text) el.id = text; else el.removeAttribute("id"); break;
      case "visible": el.hidden = !n; break;
      case "enabled":
        el.inert = !n;
        if ("disabled" in el) el.disabled = !n;
        break;
      case "alt": el.alt = text; break;
      case "source":
        if (!text) el.removeAttribute("src");
        else if (Object.hasOwn(bundle.images, text)) el.src = bundle.images[text];
        else throw Error("Unknown image " + text);
        break;
      case "min": case "max": case "step": case "value":
        if (String(el[op]) !== String(n)) el[op] = n;
        break;
      case "expand": el.toggleAttribute("data-expand", !!n); break;
      case "align": if (n !== 3) el.style.alignSelf = ["flex-start","center","flex-end"][n]; break;
      case "minWidth": case "minHeight": case "maxWidth": case "maxHeight":
      case "marginTop": case "marginRight": case "marginBottom": case "marginLeft":
        if (Number.isFinite(n) && (n || op.startsWith("max"))) el.style[op] = n + "px";
        break;
      case "orientation": el.style.setProperty("--lb-orientation", n === 0 ? "row" : "column"); break;
      case "spacing": el.style.setProperty("--lb-spacing", n + "px"); break;
      case "validateCss": validateCss(text); break;
      case "css":
        validateCss(text);
        el.style.cssText = text;
        break;
      case "global": sheet([text], false); break;
      case "boundary": el.toggleAttribute("data-boundary", !!n); delete el.dataset.scope; break;
      case "scope": scopedSheets.push(text); break;
      case "finishScope": el.dataset.scope = sheet(scopedSheets.splice(0), true); break;
      default: throw Error("Unknown DOM operation");
    }
  }
  function interactive(id) {
    const node = elements.get(id);
    return node?.isConnected && !node.disabled && !node.closest("[hidden],[inert]");
  }
  return {apply, error, interactive, attach(module) { wasm = module; }};
}

async function mountLadybyte(root, status) {
  try {
    if (!window.CSSScopeRule) throw Error("This browser requires CSS @scope support");
    const response = await fetch("resources.json");
    if (!response.ok) throw Error("Resource manifest unavailable");
    const dom = bridge(root, status, await response.json());
    const module = await Ladybyte({dom, onAbort: dom.error});
    dom.attach(module);
    return module;
  } catch (e) {
    status.role = "alert";
    status.textContent = String(e);
    throw e;
  }
}
window.ladybyte = mountLadybyte(document.querySelector("main"), document.querySelector("[role=status]"));
