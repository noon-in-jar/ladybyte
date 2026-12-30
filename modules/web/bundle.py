"""Package public Ladybyte resources for the DOM backend."""
import hashlib
import json
from pathlib import Path
import re
import shutil
import sys
import tempfile
import tomllib

TAGS = dict(panel="div", toolbar="div", label="label", button="button",
            element="div", textinput="input", textarea="textarea", fileinput="input",
            colorpicker="input", datepicker="input",
            checkbox="button", radiobutton="button", switch="button", combobox="select", select="select",
            image="img", picture="picture", canvas="canvas", slider="input", progressbar="progress", spinbox="div", separator="div",
            div="div", span="span", address="address", article="article", aside="aside", footer="footer", header="header", hgroup="hgroup", main="main", nav="nav", section="section", search="search", figure="figure", figcaption="figcaption",
            window="html", h1="h1", h2="h2", h3="h3", h4="h4", h5="h5", h6="h6", p="p", pre="pre", blockquote="blockquote", br="br", hr="hr",
            ul="ul", ol="ol", li="li", listmenu="menu", menu="menu", dl="dl", dt="dt", dd="dd", form="form", fieldset="fieldset", legend="legend", output="output", meter="meter",
            portal="div", popup="div", popover="div", dialog="dialog",
            table="table", caption="caption", colgroup="colgroup", col="col", thead="thead", tbody="tbody", tfoot="tfoot", tr="tr", th="th", td="td", details="details", summary="summary")
IMAGES = {".png": b"\x89PNG\r\n\x1a\n", ".jpg": b"\xff\xd8", ".jpeg": b"\xff\xd8",
          ".webp": b"RIFF", ".gif": b"GIF8"}
FONTS = {".woff": b"wOFF", ".woff2": b"wOF2", ".ttf": b"\0\1\0\0", ".otf": b"OTTO"}


def resolve(base, value):
    if "://" not in value:
        if ":" in value or value.startswith("/"):
            raise ValueError(f"Forbidden URL {value}")
        value = base.rsplit("/", 1)[0] + "/" + value
    scheme, _, path = value.partition("://")
    if scheme not in ("app", "builtin") or any(
            not re.fullmatch(r"[a-zA-Z0-9_~-][a-zA-Z0-9_.~-]*", part)
            for part in path.split("/")):
        raise ValueError(f"Unsafe resource {value}")
    return value


def tokens(css):
    """Scan CSS strings, comments, names and delimiters without splitting escapes."""
    i = 0
    while i < len(css):
        start = i
        c = css[i]
        if css.startswith("/*", i):
            i = css.index("*/", i + 2) + 2
            yield "comment", css[start:i]
        elif c in "\"'":
            i += 1
            while i < len(css) and css[i] != c:
                if css[i] in "\r\n\f":
                    raise ValueError("Newline in CSS string")
                i += 2 if css[i] == "\\" else 1
            if i >= len(css):
                raise ValueError("Unterminated CSS string")
            i += 1
            yield "string", css[start:i]
        elif c.isalnum() or c in "_-\\" or ord(c) >= 128:
            while i < len(css):
                ch = css[i]
                if ch == "\\":
                    escape = re.match(r"\\(?:[a-fA-F0-9]{1,6}\s?|[^\r\n\f])", css[i:])
                    if not escape:
                        raise ValueError("Malformed CSS escape")
                    i += len(escape[0])
                elif ch.isalnum() or ch in "_-" or ord(ch) >= 128:
                    i += 1
                else:
                    break
            yield "name", css[start:i]
        else:
            i += 1
            yield "space" if c.isspace() else c, c


class GlobalOnly(Exception):
    """CSS rules that cannot be isolated with @scope."""


def identifier(value):
    def decode(match):
        if match[1]:
            code = int(match[1], 16)
            return chr(code) if 0 < code <= 0x10ffff else "\ufffd"
        return match[2]
    return re.sub(r"\\(?:([0-9a-fA-F]{1,6})\s?|(.))", decode, value).lower()


def _matching_close(parts, start):
    nesting = 0
    for i in range(start, len(parts)):
        kind = parts[i][0]
        if kind in ("[", "("):
            nesting += 1
        elif kind in ("]", ")"):
            nesting -= 1
            if nesting == 0:
                return i
    return None


def _nth_filter(parts):
    depth = 0
    for i, (kind, raw) in enumerate(parts):
        if kind in ("[", "("):
            depth += 1
        elif kind in ("]", ")"):
            depth -= 1
        elif not depth and kind == "name" and identifier(raw) == "of":
            return parts[:i], parts[i+1:]
    return None


def project_language_ranges(parts):
    """Project Selectors 4 language ranges (including unsupported browser forms).

    Matching uses an authored semantic marker, never the translated CSS text.
    Each alternative has one attribute's specificity, like :lang().
    """
    ranges, expect_range = [], True
    for kind, raw in parts:
        if kind in ("space", "comment"):
            continue
        if expect_range:
            if kind not in ("name", "string"):
                raise ValueError("Invalid :lang() language range")
            value = identifier(raw[1:-1] if kind == "string" else raw)
            ranges.append('x' + value.encode("utf-8").hex())
        elif kind != ",":
            raise ValueError("Invalid :lang() language list")
        expect_range = not expect_range
    if expect_range or not ranges:
        raise ValueError("Empty :lang() language list")
    arms = [f'[data-lb-lang-match~="{token}"]' for token in ranges]
    return arms[0] if len(arms) == 1 else ":is(" + ", ".join(arms) + ")"


def _project_selector(parts, scoped, logical=False, nested_scope=False):
    if scoped or logical:
        # Guard each authored compound, including inside selector functions.
        result, compound = [], []
        depth = 0
        def flush():
            if not compound:
                return
            anchor_only = not scoped and logical and "".join(v for k,v in compound if k!="comment").lower() in (":scope",":where(:scope)",":root")
            qualifier = ((scoped if isinstance(scoped,str) else ':where(:scope, :scope *)') if scoped else '') + ("" if anchor_only else AUTHORED)
            first = next((i for i, (kind, _) in enumerate(compound) if kind != "comment"), None)
            if first is None:
                result.extend(raw for _, raw in compound)
            elif compound[first][0] in ("name", "*"):
                result.append(_project_selector(compound[:first+1], False, nested_scope=scoped) + qualifier
                              + _project_selector(compound[first+1:], False, nested_scope=scoped))
            else:
                result.append(qualifier + _project_selector(compound, False, nested_scope=scoped))
            compound.clear()
        for kind, raw in parts:
            if not depth and kind in ("space", ">", "+", "~", ","):
                flush()
                result.append(raw)
            else:
                compound.append((kind, raw))
                if kind in ("[", "("):
                    depth += 1
                elif kind in ("]", ")"):
                    depth -= 1
        flush()
        return "".join(result)
    result, previous, attribute, i = [], "", 0, 0
    while i < len(parts):
        kind, raw = parts[i]
        if not attribute and kind == ":" and i+2 < len(parts) and parts[i+1][0] == "name" and parts[i+2][0] == "(":
            name = identifier(parts[i+1][1])
            closing = _matching_close(parts, i+2)
            if closing is not None:
                inner = parts[i+3:closing]
                if name == "lang":
                    result.append(project_language_ranges(inner))
                elif name == "dir":
                    significant = [(kind, raw) for kind, raw in inner if kind not in ("space", "comment")]
                    if len(significant) != 1 or significant[0][0] != "name":
                        raise ValueError("Expected one :dir() identifier")
                    direction = identifier(significant[0][1])
                    direction = direction if direction in ("ltr", "rtl") else "never"
                    result.append(f'[data-lb-semantic-dir="{direction}"]')
                elif name in ("is", "where", "not", "has"):
                    value = selector(inner, nested_scope, logical=True, relative=name=="has")
                    result.append(":"+name+"("+value+")")
                elif name in ("nth-child", "nth-last-child") and (filtered := _nth_filter(inner)):
                    formula, filter_parts = filtered
                    # Keep the An+B grammar separate from the selector grammar.
                    normalized = normalize_nth_formula(formula)
                    if normalized and AN_PLUS_B.fullmatch(normalized):
                        result.append(":"+name+"("+normalized+" of "+selector(filter_parts, nested_scope, logical=True)+")")
                    else:
                        result.extend(raw for _, raw in parts[i:closing+1])
                else:
                    result.extend(raw for _, raw in parts[i:closing+1])
                previous = ")"
                i = closing+1
                continue
        if not attribute and kind == ":" and previous != ":":
            j = i+1
            while j < len(parts) and parts[j][0] == "comment":
                j += 1
            if j < len(parts) and parts[j][0] == "name":
                pseudo = identifier(parts[j][1])
                end = j+1
                while end < len(parts) and parts[end][0] == "comment":
                    end += 1
                if pseudo in ("enabled", "disabled", "checked", "required", "optional", "read-only", "read-write", "placeholder-shown", "open", "popover-open", "modal", "valid", "invalid", "user-valid", "user-invalid", "in-range", "out-of-range", "focus", "focus-visible", "link", "visited", "default", "indeterminate") and (end == len(parts) or parts[end][0] != "("):
                    result.append(project_control_state(pseudo))
                    previous = ")"
                    i = j+1
                    continue
        if kind == "[":
            attribute += 1
        if kind == "]":
            attribute -= 1
        name = identifier(raw)
        if not attribute and kind == "name" and name in TAGS and previous in (
                "", "space", ",", ">", "+", "~", "("):
            raw = TAGS[name] + ':where([data-lb="' + ("listmenu" if name == "menu" else "popup" if name == "popover" else name) + '" i]' + (',[data-lb-inline]' if name in ("span", "br") else "") + ')'
        result.append(raw)
        if kind != "comment":
            previous = kind
        i += 1
    return "".join(result)


AUTHORED = ":where([data-lb], [data-lb-inline])"
NON_WIDGET = ":where(:not([data-lb], [data-lb-inline]))"
# Same control applicability as the shared C++ selector matcher.
ENABLED_CONTROLS = ("Button", "CheckBox", "RadioButton", "Switch", "Slider", "SpinBox",
                    "ComboBox", "Select", "TextInput", "TextArea", "ColorPicker", "DatePicker",
                    "FileInput", "Fieldset")
CHECKED_CONTROLS = ("CheckBox", "RadioButton", "Switch")


def project_control_state(name):
    if name in ("default", "indeterminate"):
        kinds = ("Button", "CheckBox", "RadioButton") if name == "default" else ("RadioButton", "CheckBox", "ProgressBar")
        guard = ", ".join(f'[data-lb="{kind}" i]' for kind in kinds)
        return f':is(:where({guard})[data-lb-{name}], {NON_WIDGET}:{name})'

    # Authored A elements dispatch application navigation requests instead
    # of using the browser's history. Never expose browser visited state.
    if name == "link":
        return ':is(:where([data-lb-inline]):any-link, :where(:not([data-lb-inline])):link)'
    if name == "visited":
        return ':where(:not([data-lb-inline])):visited'
    if name in ("open", "popover-open", "modal"):
        types = {"open": ("Details", "Dialog", "ComboBox", "Select"),
                 "popover-open": ("Popup",), "modal": ("Dialog",)}[name]
        guard = ":where(" + ", ".join(f'[data-lb="{kind}" i]' for kind in types) + ")"
        return f":is({guard}:{name}, {NON_WIDGET}:{name})"
    editors = ':where([data-lb="TextInput" i], [data-lb="TextArea" i])'
    if name in ("focus", "focus-visible"):
        spin = ':where([data-lb="SpinBox" i])'
        other = ':where(:not([data-lb="SpinBox" i]))'
        return f':is({spin}[data-lb-{name}], {other}:{name})'
    if name in ("in-range", "out-of-range"):
        guard = ':where([data-lb="Slider" i], [data-lb="SpinBox" i]):where(:not([data-lb-a-disabled], [data-lb-a-disabled] *))'
        return f':is({guard}[data-lb-range-state="{name}"], {NON_WIDGET}:{name})'
    if name in ("user-valid", "user-invalid"):
        candidate = ':where(:not([data-lb-a-disabled], [data-lb-a-disabled] *, [data-lb-a-readonly])[data-lb-validation-interacted])'
        return f':is({editors}{candidate}[data-lb-validation="{name[5:]}"], {NON_WIDGET}:{name})'
    if name in ("valid", "invalid"):
        candidate = ':where(:not([data-lb-a-disabled], [data-lb-a-disabled] *, [data-lb-a-readonly]))'
        containers = ':where([data-lb="Form" i], [data-lb="Fieldset" i])'
        return f':is({editors}{candidate}[data-lb-validation="{name}"], {containers}[data-lb-validation="{name}"], {NON_WIDGET}:{name})'
    if name in ("required", "optional"):
        state = "[data-lb-a-required]" if name == "required" else ":not([data-lb-a-required])"
        return f":is({editors}{state}, {NON_WIDGET}:{name})"
    if name == "placeholder-shown":
        return f':is({editors}:where([placeholder]:not([placeholder=""])):placeholder-shown, {NON_WIDGET}:placeholder-shown)'
    if name in ("read-only", "read-write"):
        writable = ':where([data-lb="TextInput" i], [data-lb="TextArea" i], [data-lb="SpinBox" i]):not([data-lb-a-disabled], [data-lb-a-disabled] *, [data-lb-a-readonly])'
        state = writable if name == "read-write" else f"{AUTHORED}:not({writable})"
        return f":is({state}, {NON_WIDGET}:{name})"
    types = CHECKED_CONTROLS if name == "checked" else ENABLED_CONTROLS
    guard = ":where(" + ", ".join(f'[data-lb="{kind}" i]' for kind in types) + ")"
    if name == "checked":
        state = "[data-lb-a-checked]:where(:not([data-lb-indeterminate]))"
    else:
        # Effective disabled state inherits from any authored ancestor. Keep
        # the type guard at zero weight; the state has one pseudo-class weight.
        condition = "[data-lb-a-disabled], [data-lb-a-disabled] *"
        state = (":not(" if name == "enabled" else ":is(") + condition + ")"
    return f":is({guard}{state}, {NON_WIDGET}:{name})"

STRUCTURAL = {"empty", "first-child", "last-child", "only-child", "first-of-type",
              "last-of-type", "only-of-type", "nth-child", "nth-last-child",
              "nth-of-type", "nth-last-of-type"}
AN_PLUS_B = re.compile(r"(?:odd|even|[+-]?\d+|[+-]?(?:\d+)?n(?:\s*[+-]\s*\d+)?)", re.I)


def project_structural_pseudo(name, formula, known_type=None):
    if name == "empty":
        return f":is([data-lb-empty], {NON_WIDGET}:empty, :where([data-lb-inline]):empty)"
    of_type = name.endswith("of-type")
    only = name.startswith("only-")
    direction = "nth-last-child" if "last" in name else "nth-child"
    pattern = formula or "1"
    native = ":" + name + (f"({formula})" if formula else "")
    if not of_type:
        match = f":{direction}({pattern} of {AUTHORED})"
        if only:
            match += f":where(:nth-last-child(1 of {AUTHORED}))"
        return f":is({AUTHORED}{match}, {NON_WIDGET}{native})"
    # Logical types can share DOM tags; filter siblings by the data-lb
    # value, not by HTML tag. Every arm retains one pseudo-class weight.
    widget_types = [known_type] if known_type else sorted((set(TAGS) | {"body"}) - {"menu", "popover"})
    arms = []
    for kind in widget_types:
        guard = f':where([data-lb="{kind}" i])'
        arm = f"{guard}:{direction}({pattern} of {guard})"
        if only:
            arm += f":where(:nth-last-child(1 of {guard}))"
        arms.append(arm)
    return ":is(" + ", ".join(arms + [":where([data-lb-inline])" + native, NON_WIDGET + native]) + ")"



def normalize_nth_formula(parts):
    normalized = []
    for kind, raw in parts:
        if kind == "comment":
            # +/**/n is a legal plus followed by an identifier; 2/**/n
            # is not a dimension. Preserve other lexical boundaries.
            if "".join(normalized).strip() != "+":
                normalized.append(" ")
        elif kind == "name" and "\\" in raw:
            decoded = identifier(raw)
            numeric_prefix = re.match(r"-?\d+", raw)
            if numeric_prefix:
                if not re.fullmatch(r"-?\d+n(?:-\d*)?", decoded, re.I):
                    return None
            elif not re.fullmatch(r"(?:odd|even|-?n(?:-\d*)?)", decoded, re.I):
                return None
            normalized.append(decoded)
        else:
            normalized.append(raw)
    return "".join(normalized).strip()

def project_structural(selector):
    parts = list(tokens(selector))
    result, depth, i, start = [], 0, 0, 0
    while i < len(parts):
        kind, raw = parts[i]
        if (depth == 0 and kind == ":" and i+1 < len(parts) and
                (i == 0 or parts[i-1][0] != ":") and parts[i+1][0] == "name"):
            name = identifier(parts[i+1][1])
            if name in STRUCTURAL:
                end = i+2
                formula = None
                if end < len(parts) and parts[end][0] == "(":
                    closing = end+1
                    while closing < len(parts) and parts[closing][0] not in ("(", ")"):
                        closing += 1
                    if closing < len(parts) and parts[closing][0] == ")":
                        formula = normalize_nth_formula(parts[end+1:closing])
                        end = closing+1
                functional = name.startswith("nth-")
                if ((functional and formula and AN_PLUS_B.fullmatch(formula)) or
                        (not functional and formula is None and (end >= len(parts) or parts[end][0] != "("))):
                    prefix = "".join(r for _, r in parts[start:i])
                    known = re.match(r'^[a-z][a-z0-9_-]*:where\(\[data-lb="([a-z0-9_-]+)" i\]', prefix, re.I)
                    known_type = known[1] if known else ("body" if re.match(r"^body(?=[:.#\[]|$)", prefix, re.I) else None)
                    result.append(project_structural_pseudo(name, formula, known_type))
                    i=end
                    continue
        if kind in ("[", "("):
            depth += 1
        elif kind in ("]", ")"):
            depth -= 1
        result.append(raw)
        if depth == 0 and kind in ("space", ">", "+", "~", ","):start=i+1
        i += 1
    return "".join(result)



PROJECTED_ATTRIBUTES = {"dir", "lang", "disabled", "hidden", "checked", "open", "required", "readonly"}
SENSITIVE_ATTRIBUTES = {"id", "class", "name", "href", "title", "value", "datetime", "cite", "style"}


def project_attribute(parts):
    # Tokenized bracket content; do not touch strings or CSS declarations.
    # An operator such as ~= is one contiguous token pair; never turn
    # invalid authored CSS such as "~ =" into a valid projected selector.
    for j, (kind, _) in enumerate(parts):
        if kind in ("~", "|", "^", "$", "*") and (j+1 == len(parts) or parts[j+1][0] != "="):
            return "".join(raw for _, raw in parts)
    significant = [(kind, raw) for kind, raw in parts if kind not in ("space", "comment")]
    if not significant or significant[0][0] != "name":
        return "".join(raw for _, raw in parts)
    name = identifier(significant[0][1])
    i, operator, value, flag = 1, None, None, None
    if i < len(significant):
        kind, raw = significant[i]
        if kind == "=":
            operator = "="
            i += 1
        elif kind in ("~", "|", "^", "$", "*") and i+1 < len(significant) and significant[i+1][0] == "=":
            operator = raw+"="
            i += 2
        else:
            return "".join(raw for _, raw in parts)
        if i >= len(significant) or significant[i][0] not in ("name", "string"):
            return "".join(raw for _, raw in parts)
        value = significant[i][1]
        i += 1
        if i < len(significant) and significant[i][0] == "name":
            flag = identifier(significant[i][1])
            i += 1
        if i != len(significant) or flag not in (None, "i", "s"):
            return "".join(raw for _, raw in parts)
    if name in PROJECTED_ATTRIBUTES:
        if operator is None:
            return "data-lb-a-"+name
        fold = flag == "i" or (flag is None and name in ("dir", "lang"))
        return "data-lb-a-"+name+operator+value+(" i" if fold else "")
    if flag == "s" and (name in SENSITIVE_ATTRIBUTES or name.startswith("data-")):
        return significant[0][1]+operator+value
    return "".join(raw for _, raw in parts)


def project_attributes(parts):
    result, i = [], 0
    while i < len(parts):
        if parts[i][0] == "[":
            closing = i+1
            while closing < len(parts) and parts[closing][0] != "]":
                closing += 1
            if closing < len(parts):
                result.append(parts[i])
                result.extend(tokens(project_attribute(parts[i+1:closing])))
                result.append(parts[closing])
                i=closing+1
                continue
        result.append(parts[i])
        i += 1
    return result

def selector(parts, scoped, logical=False, relative=False):
    projected = _project_selector(project_attributes(parts), scoped, logical)
    # Body is the real document body, but its authored children are
    # mounted in a safe-area host. Add an exact zero-specificity wrapper
    # hop only when a child combinator might have Body on its left.
    arms, arm, depth = [], [], 0
    for kind, raw in tokens(projected):
        if not depth and kind == ",":
            arms.append(arm)
            arm = []
            continue
        if kind in ("[", "("):
            depth += 1
        elif kind in ("]", ")"):
            depth -= 1
        arm.append((kind, raw))
    arms.append(arm)
    result = []
    for arm in arms:
        raw_arm = "".join(raw for _, raw in arm)
        result.append(raw_arm)
        if relative and raw_arm.lstrip().startswith(">"):
            result.append(" > :where([data-lb-document-host]) > "+raw_arm.lstrip()[1:].lstrip())
        depth, compound_start, last = 0, 0, None
        for i, (kind, raw) in enumerate(arm):
            if not depth and kind in ("space", ">", "+", "~"):
                if kind == ">" and last is not None:
                    # Whitespace preceding an explicit combinator does
                    # not start a new compound.
                    first = next((token for token in arm[compound_start:last+1]
                                  if token[0] != "comment"), ("", ""))
                    if first[0] != "name" or identifier(first[1]) == "body":
                        before = "".join(t[1] for t in arm[:last+1])
                        after = "".join(t[1] for t in arm[i+1:])
                        result.append(before + ':where(body[data-lb="Body" i])'
                                      + ' > :where([data-lb-document-host]) > ' + after.lstrip())
                # A non-whitespace separator ends the previous compound.
                if kind != "space":
                    last = None
                continue
            if not depth and kind != "comment":
                if last is None or any(t[0] == "space" for t in arm[last+1:i]):
                    compound_start = i
                last = i
            if kind in ("[", "("):
                depth += 1
            elif kind in ("]", ")"):
                depth -= 1
                if not depth:
                    last = i
    return project_structural(",".join(result))


# Feature tests describe the authored Ladybyte selector vocabulary, not all
# possible HTML tag names (a browser accepts even a nonexistent widget).
QUERY_INLINE_TYPES = set("strong em b i code kbd samp small sub sup span br abbr bdi bdo cite data dfn mark q s time u var ins del wbr ruby rt rp a".split())
QUERY_TYPES = set(TAGS) | QUERY_INLINE_TYPES | {"html", "body"}
QUERY_SIMPLE_PSEUDOS = set("root focus focus-visible focus-within scope enabled disabled checked required optional read-only read-write placeholder-shown open popover-open modal valid invalid user-valid user-invalid in-range out-of-range hover active any-link link visited default indeterminate".split()) | {s for s in STRUCTURAL if not s.startswith("nth-")}
QUERY_GENERATED_HOSTS = set("label button panel toolbar form div address article aside footer header hgroup main nav section search figure figcaption h1 h2 h3 h4 h5 h6 p pre blockquote legend output".split())
QUERY_FALSE = "(ladybyte-unknown-feature: yes)"
QUERY_IDENT = re.compile(r"^(?:[a-zA-Z_\x80-\U0010ffff]|\\|-(?:[a-zA-Z_\x80-\U0010ffff-]|\\))")


def query_selector_valid(parts, *, list_allowed=False, relative=False, depth=0, in_has=False):
    """Check original syntax before projection, including forgiving-list arms.

    Keep this independent of ordinary style matching, which still permits
    forgiving lists. The Web substrate tests the resulting projected syntax.
    """
    if depth > 16 or sum(len(raw) for _, raw in parts) > 65536:
        return False
    i, compounds, arms = 0, 0, 0

    def kind():
        return parts[i][0] if i < len(parts) else "end"

    def skip(comments_only=False):
        nonlocal i
        space = False
        while kind() == "comment" or (not comments_only and kind() == "space"):
            space |= kind() == "space"
            i += 1
        return space

    def ident():
        nonlocal i
        if kind() != "name" or not QUERY_IDENT.match(parts[i][1]):
            raise ValueError("Expected CSS identifier")
        value = identifier(parts[i][1])
        i += 1
        return value

    def argument():
        nonlocal i
        if kind() != "(":
            raise ValueError("Expected selector function argument")
        end = _matching_close(parts, i)
        if end is None:
            raise ValueError("Unclosed selector function")
        value = parts[i+1:end]
        i = end+1
        return value

    def attribute():
        nonlocal i
        i += 1
        skip()
        ident()
        skip()
        if kind() != "]":
            if kind() in ("~", "|", "^", "$", "*"):
                i += 1
                skip(True)
            if kind() != "=":
                raise ValueError("Invalid selector attribute operator")
            i += 1
            skip()
            if kind() == "string":
                i += 1
            else:
                ident()
            skip()
            if kind() == "name":
                if ident() not in ("i", "s"):
                    raise ValueError("Invalid selector attribute modifier")
                skip()
        if kind() != "]":
            raise ValueError("Expected closing attribute bracket")
        i += 1

    try:
        while True:
            skip()
            if relative and compounds == 0 and kind() in (">", "+", "~"):
                i += 1
                skip()
            subject = None
            present = False
            if kind() == "name":
                subject = ident()
                if subject not in QUERY_TYPES:
                    return False
                present = True
            elif kind() == "*":
                i += 1
                present = True
            skip(True)
            simple_count = 0
            pseudo_element = False
            while kind() in ("#", ".", "[", ":"):
                simple_count += 1
                if simple_count > 256:
                    return False
                if kind() in ("#", "."):
                    marker = kind()
                    i += 1
                    if marker == ".":
                        skip(True)
                    ident()
                elif kind() == "[":
                    attribute()
                else:
                    i += 1
                    skip(True)
                    double = kind() == ":"
                    if double:
                        i += 1
                        skip(True)
                    pseudo = ident()
                    if pseudo in ("before", "after") or (double and pseudo in ("placeholder", "marker", "backdrop")):
                        if depth or relative:
                            return False
                        hosts = {"placeholder": {"textinput", "textarea"}, "marker": {"li"},
                                 "backdrop": {"dialog"}}.get(pseudo, QUERY_GENERATED_HOSTS)
                        if subject is not None and subject not in hosts:
                            return False
                        pseudo_element = True
                        break
                    if double:
                        return False
                    if pseudo in ("is", "where", "not", "has"):
                        if pseudo == "has" and in_has:
                            return False
                        if not query_selector_valid(argument(), list_allowed=True, relative=pseudo=="has",
                                                    depth=depth+1, in_has=in_has or pseudo=="has"):
                            return False
                    elif pseudo == "lang":
                        arg = argument()
                        if any(k=="name" and not QUERY_IDENT.match(v) for k,v in arg):
                            return False
                        project_language_ranges(arg)
                    elif pseudo == "dir":
                        arg = [(k,v) for k,v in argument() if k not in ("space","comment")]
                        if len(arg)!=1 or arg[0][0]!="name" or identifier(arg[0][1]) not in ("ltr","rtl"):
                            return False
                    elif pseudo in STRUCTURAL and pseudo.startswith("nth-"):
                        arg = argument()
                        filtered = _nth_filter(arg)
                        if filtered:
                            if pseudo not in ("nth-child", "nth-last-child"):
                                return False
                            arg, inner = filtered
                            if not query_selector_valid(inner, list_allowed=True, depth=depth+1, in_has=in_has):
                                return False
                        normalized = normalize_nth_formula(arg)
                        if not normalized or not AN_PLUS_B.fullmatch(normalized):
                            return False
                        # Native An+B coefficients are signed 32-bit values.
                        # Browsers may accept larger values by clamping them.
                        for number in re.findall(r"[+-]?\s*\d+", normalized):
                            digits = re.sub(r"\s+", "", number)
                            if len(digits.lstrip("+-").lstrip("0")) > 10 or not -(2**31) <= int(digits) < 2**31:
                                return False
                    elif pseudo not in QUERY_SIMPLE_PSEUDOS or kind() == "(":
                        return False
                present = True
                skip(True)
            if not present and not pseudo_element:
                return False
            space = skip()
            compounds += 1
            if compounds > 64:
                return False
            if kind() in ("end", ","):
                arms += 1
                if kind() == "end":
                    return arms <= 256
                if not list_allowed or arms >= 256:
                    return False
                i += 1
                compounds = 0
            elif pseudo_element:
                return False
            elif kind() in (">", "+", "~"):
                i += 1
            elif not space:
                return False
    except (ValueError, UnicodeError):
        return False


def project_selector_query(parts):
    if not query_selector_valid(parts):
        return QUERY_FALSE
    try:
        projected = selector(parts, False)
        # One complex selector per selector() operand. Body transparency can
        # introduce additional top-level alternatives; require every arm.
        arms, start, depth = [], 0, 0
        projected_parts = list(tokens(projected))
        for i, (kind, _) in enumerate(projected_parts+[("end", "")]):
            if kind in ("[", "("):
                depth += 1
            elif kind in ("]", ")"):
                depth -= 1
            if kind=="end" or (kind=="," and depth==0):
                arms.append("selector("+"".join(raw for _,raw in projected_parts[start:i]).strip()+")")
                start=i+1
        return arms[0] if len(arms)==1 else "("+" and ".join(arms)+")"
    except (ValueError, UnicodeError):
        return QUERY_FALSE


def project_supports_condition(parts, depth=0):
    """Rewrite only actual selector() feature operands, not declaration data."""
    if depth > 64:
        raise ValueError("Feature condition nesting limit exceeded")
    out, i = [], 0
    while i < len(parts):
        kind, raw = parts[i]
        if kind=="name" and i+1<len(parts) and parts[i+1][0]=="(":
            end = _matching_close(parts, i+1)
            if end is None:
                raise ValueError("Unclosed feature function")
            out.append(project_selector_query(parts[i+2:end]) if identifier(raw)=="selector"
                       else "".join(v for _,v in parts[i:end+1]))
            i=end+1
        elif kind=="(":
            end=_matching_close(parts,i)
            if end is None:
                raise ValueError("Unclosed feature group")
            inner=parts[i+1:end]
            visible=[(k,v) for k,v in inner if k not in ("space","comment")]
            declaration=len(visible)>=2 and visible[0][0]=="name" and visible[1][0]==":"
            out.append("("+("".join(v for _,v in inner) if declaration else project_supports_condition(inner,depth+1))+")")
            i=end+1
        else:
            out.append(raw)
            i+=1
    return "".join(out)


def import_suffix(parts):
    """Parse optional layer, feature query, and media suffixes in order."""
    def skip(i, comments_only=False):
        while i < len(parts) and (parts[i][0] == "comment" or
                                  (not comments_only and parts[i][0] == "space")):
            i += 1
        return i

    i = skip(0)
    layer = None
    if i < len(parts) and parts[i][0] == "name" and identifier(parts[i][1]) == "layer":
        i += 1
        layer = ""
        if i < len(parts) and parts[i][0] == "(":
            start = i + 1
            i = skip(start)
            # A CSS identifier may begin with an escape, non-ASCII, or a hyphen
            # followed by an identifier start; a digit token is not an identifier.
            initial = r"(?:[a-zA-Z_\x80-\U0010ffff]|\\)"
            name_start = re.compile(r"^(?:" + initial + r"|-(?:-|" + initial + r"))")
            reserved = {"initial", "inherit", "unset", "revert", "revert-layer"}
            while True:
                if (i == len(parts) or parts[i][0] != "name" or
                        not name_start.match(parts[i][1]) or identifier(parts[i][1]) in reserved):
                    raise ValueError("Invalid @import layer name")
                i = skip(i + 1, True)
                if i < len(parts) and parts[i][0] == ".":
                    i = skip(i + 1, True)
                    continue
                break
            i = skip(i)
            if i == len(parts) or parts[i][0] != ")":
                raise ValueError("Invalid layer() in @import")
            layer = "".join(raw for _, raw in parts[start:i])
            i += 1
    i = skip(i)
    supports = None
    if i < len(parts) and parts[i][0] == "name" and identifier(parts[i][1]) == "supports":
        nxt = skip(i + 1)
        if nxt < len(parts) and parts[nxt][0] == "(":
            if nxt != i + 1:
                raise ValueError("Expected adjacent supports() in @import")
            start = i = skip(nxt + 1)
            closers = [")"]
            while i < len(parts):
                kind = parts[i][0]
                if kind in ("(", "[", "{"):
                    if len(closers) >= 64:
                        raise ValueError("Import feature condition nesting limit")
                    closers.append({"(": ")", "[": "]", "{": "}"}[kind])
                elif kind in (")", "]", "}"):
                    if closers.pop() != kind:
                        raise ValueError("Unbalanced import feature condition")
                    if not closers:
                        break
                i += 1
            if closers or start == i:
                raise ValueError("Expected nonempty supports() condition")
            condition = parts[start:i]
            visible = [(k, v) for k, v in condition if k not in ("space", "comment")]
            if not visible:
                raise ValueError("Expected nonempty supports() condition")
            supports = "".join(raw for _, raw in condition).strip()
            if len(visible) >= 2 and visible[0][0] == "name" and visible[1][0] == ":":
                supports = "(" + supports + ")"
            supports = project_supports_condition(list(tokens(supports)))
            i = skip(i + 1)
    if i == len(parts):
        return layer, supports, None
    if parts[i][0] not in ("name", "("):
        raise ValueError("Expected media query list after @import")
    for pos in range(i, len(parts)):
        kind, raw = parts[pos]
        if kind in ("@", "{", "}", ";"):
            raise ValueError("Invalid @import media condition")
        if kind == "name":
            nxt = skip(pos + 1)
            if nxt < len(parts) and parts[nxt][0] == "(":
                if identifier(raw) in ("supports", "layer"):
                    raise ValueError("Misplaced @import condition")
                if identifier(raw) in ("url", "src", "image-set", "-webkit-image-set", "image", "paint", "element") or "\\" in raw:
                    raise ValueError("Resource or unsupported function in @import media condition")
    return layer, supports, "".join(raw for _, raw in parts[i:]).strip()


COMPONENT_SCOPE_GUARD = ':where([data-lb-component-scope-placeholder], [data-lb-component-scope-placeholder] *)'


def scope_prelude(parts):
    """Parse @scope's optional root and to(limit) token ranges."""
    i = 0
    def skip(index):
        while index < len(parts) and parts[index][0] in ("space", "comment"):
            index += 1
        return index
    i = skip(i)
    if i+1 >= len(parts) or parts[i][0] != "@" or identifier(parts[i+1][1]) != "scope":
        raise ValueError("Invalid @scope prelude")
    i = skip(i+2)
    def read_list(index):
        if index >= len(parts) or parts[index][0] != "(":
            raise ValueError("Expected @scope selector list")
        end = _matching_close(parts,index)
        if end is None:
            raise ValueError("Unclosed @scope selector list")
        value = parts[index+1:end]
        if not any(k not in ("space","comment") for k,_ in value):
            raise ValueError("Empty @scope selector list")
        if any(value[j][0]==":" and value[j+1][0]==":" for j in range(len(value)-1)):
            raise ValueError("Pseudo-elements cannot be @scope roots or limits")
        return value,skip(end+1)
    start,limit=None,None
    if i<len(parts) and parts[i][0]=="(":
        start,i=read_list(i)
    if i<len(parts):
        if parts[i][0]!="name" or identifier(parts[i][1])!="to":
            raise ValueError("Expected to in @scope prelude")
        next_i=skip(i+1)
        if next_i==i+1:
            raise ValueError("Expected whitespace after @scope to")
        limit,i=read_list(next_i)
    if i!=len(parts):
        raise ValueError("Unexpected @scope prelude tokens")
    return start,limit


def scope_selector_parts(parts, relative):
    """Anchor a standard scoped selector without increasing specificity."""
    arms, first, depth = [],0,0
    for i,(kind,raw) in enumerate(parts+[("end","")]):
        if kind in ("[","("):depth+=1
        elif kind in ("]",")"):depth-=1
        if kind!="end" and (kind!="," or depth):continue
        arm=parts[first:i];first=i+1
        while arm and arm[0][0] in ("space","comment"):arm=arm[1:]
        while arm and arm[-1][0] in ("space","comment"):arm=arm[:-1]
        if not arm:raise ValueError("Empty scoped selector")
        explicit,attribute,colon=False,0,False
        value=[]
        for j,(k,v) in enumerate(arm):
            if k=="[":attribute+=1
            elif k=="]":attribute-=1
            if not attribute and k=="&":
                explicit=True
                if j+1<len(arm) and arm[j+1][0]=="name":raise ValueError("A type selector cannot follow &")
                value.append(":where(:scope)")
            else:
                if not attribute and colon and k=="name" and identifier(v)=="scope":explicit=True
                value.append(v)
            if k not in ("space","comment"):colon=k==":"
        if relative and (arm[0][0] in (">","+","~","|") or not explicit):
            value.insert(0,":where(:scope) ")
        arms.append("".join(value))
    return list(tokens(", ".join(arms)))



def pending_at_rule(parts):
    start = next((i for i, (k, _) in enumerate(parts) if k not in ("space", "comment")), len(parts))
    if start+1 < len(parts) and parts[start][0] == "@" and parts[start+1][0] == "name":
        return identifier(parts[start+1][1])
    return ""


def custom_declaration(parts, property_descriptors=False):
    significant = [(k, v) for k,v in parts if k not in ("space","comment")]
    return (len(significant)>=2 and significant[0][0]=="name" and
            (identifier(significant[0][1]).startswith("--") or
             (property_descriptors and identifier(significant[0][1])=="initial-value")) and significant[1][0]==":")


def nested_selector(parts, parent=None, allow_relative=False):
    """Lower CSS & to :is(parent), once per top-level selector arm."""
    reference = ":is(" + parent + ")" if parent is not None else ":where(:scope)"
    arms, first, depth = [], 0, 0
    for i, (kind, raw) in enumerate(parts + [("end", "")]):
        if kind in ("[", "("):
            depth += 1
        elif kind in ("]", ")"):
            depth -= 1
        if kind != "end" and (kind != "," or depth):
            continue
        arm = parts[first:i]
        while arm and arm[0][0] in ("space", "comment"):
            arm = arm[1:]
        while arm and arm[-1][0] in ("space", "comment"):
            arm = arm[:-1]
        if not arm:
            raise ValueError("Empty nested selector")
        value, explicit, attribute = [], False, 0
        for j, (token, spelling) in enumerate(arm):
            if token == "[":
                attribute += 1
            elif token == "]":
                attribute -= 1
            if token == "&" and not attribute:
                if j+1 < len(arm) and arm[j+1][0] == "name":
                    raise ValueError("A type selector cannot follow &")
                value.append(reference)
                explicit = True
            else:
                value.append(spelling)
        relative = arm[0][0] in (">", "+", "~", "|")
        if relative and parent is None and not allow_relative:
            raise ValueError("Relative selector requires a parent rule")
        if parent is not None and (relative or not explicit):
            value.insert(0, reference + " ")
        elif allow_relative and relative and parent is None:
            value.insert(0, ":where(:scope) ")
        if sum(map(len, value)) > 65536:
            raise ValueError("Expanded selector exceeds 65536 bytes")
        arms.append("".join(value))
        first = i+1
    result = ", ".join(arms)
    if len(result) > 65536:
        raise ValueError("Expanded selector exceeds 65536 bytes")
    return result


def lower_nesting(css):
    """Flatten authored nesting before projecting widget selectors.

    A declaration run uses its parent's exact selector list, while an
    explicitly nested rule uses the parent list wrapped in :is(). Preserve
    order, at-rule boundaries, strings, escapes and resource references;
    translate() still owns URL validation and selector projection.
    """
    parts = list(tokens(css))
    pos = 0
    groups = {"layer", "media", "supports", "container", "scope"}
    budget = 8 * 1024 * 1024
    def raw(tokens):
        return "".join(text for _, text in tokens)

    def read(depth=0, property_descriptors=False):
        nonlocal pos
        if depth > 128:
            raise ValueError("CSS nesting exceeds 128 blocks")
        result, pending, closers = [], [], []
        while pos < len(parts):
            kind, text = parts[pos]
            pos += 1
            if kind in ("(", "["):
                closers.append(")" if kind == "(" else "]")
            elif kind=="{" and (closers or custom_declaration(pending, property_descriptors)):
                closers.append("}")
            elif kind in (")", "]") or (kind=="}" and closers):
                if not closers or closers.pop() != kind:
                    raise ValueError("Unbalanced CSS block")
            elif not closers:
                if kind == "{":
                    result.append((pending, read(depth+1, pending_at_rule(pending)=="property"), ""))
                    pending = []
                    continue
                if kind == ";":
                    result.append((pending, None, ";"))
                    pending = []
                    continue
                if kind == "}":
                    if not depth:
                        raise ValueError("Unexpected CSS closing brace")
                    if pending:
                        result.append((pending, None, ""))
                    return result
            pending.append((kind, text))
        if depth or closers:
            raise ValueError("Incomplete CSS block")
        if pending:
            result.append((pending, None, ""))
        return result

    def serialize(rows):
        return "".join(raw(prelude) + (terminal if children is None else
                       "{" + serialize(children) + "}") for prelude, children, terminal in rows)

    def charge(text):
        nonlocal budget
        budget -= len(text)
        if budget < 0:
            raise ValueError("CSS nesting expansion limit exceeded")
        return text

    def body(rows, parent, depth):
        if depth > 16:
            raise ValueError("CSS nesting exceeds 16 levels")
        out, declarations = [], []
        def flush():
            if declarations:
                content="".join(declarations)
                if any(kind not in ("space","comment") for kind,_ in tokens(content)):
                    out.append(charge(parent + "{") + content + "}")
                else:
                    out.append(content)
                declarations.clear()
        for prelude, children, terminal in rows:
            at = pending_at_rule(prelude)
            if children is None:
                if at:
                    raise ValueError("Unsupported at-rule nested in a style rule")
                declarations.append(raw(prelude) + terminal)
                continue
            flush()
            if at:
                if at not in groups:
                    raise ValueError("Unsupported at-rule nested in a style rule")
                if at=="scope":
                    start,limit=scope_prelude(prelude)
                    start=nested_selector(start,parent) if start is not None else parent
                    header="@scope ("+start+")"
                    if limit is not None:header+=" to ("+raw(limit)+")"
                    out.append(header+"{"+sheet(children,True)+"}")
                else:
                    out.append(raw(prelude) + "{" + body(children, parent, depth+1) + "}")
            else:
                out.append(style(prelude, children, parent, depth+1))
        flush()
        return "".join(out)

    def style(prelude, rows, parent, depth, scoped_context=False):
        # Keep flat styles byte-for-byte, unless an actual parent selector
        # must be inserted. Nested selectors are projected only afterwards.
        nested = any(children is not None or pending_at_rule(p) for p, children, _ in rows)
        name = nested_selector(prelude, parent,scoped_context) if nested or parent is not None or any(k == "&" for k, _ in prelude) else raw(prelude)
        if not nested:
            return charge(name) + "{" + serialize(rows) + "}"
        prefix = charge(name + "{}") if not rows or rows[0][1] is not None else ""
        return prefix + body(rows, name, depth)

    def sheet(rows,scoped_context=False):
        out,declarations=[],[]
        def flush():
            if declarations:
                content="".join(declarations)
                if any(kind not in ("space","comment") for kind,_ in tokens(content)):
                    out.append(charge(":where(:scope){")+content+"}")
                else:out.append(content)
                declarations.clear()
        for prelude, children, terminal in rows:
            if children is None:
                if scoped_context and not pending_at_rule(prelude):
                    declarations.append(raw(prelude)+terminal)
                else:
                    flush();out.append(raw(prelude)+terminal)
                continue
            flush()
            at = pending_at_rule(prelude)
            if at in groups:
                out.append(raw(prelude) + "{" + sheet(children,scoped_context or at=="scope") + "}")
            elif at:
                out.append(raw(prelude) + "{" + serialize(children) + "}")
            else:
                out.append(style(prelude, children, None, 0,scoped_context))
        flush()
        return "".join(out)
    return sheet(read())


def translate(css, uri, assets, load, scoped=False):
    context = []
    parts = list(tokens(lower_nesting(css)))
    out, pending, stack = [], [], []
    i = 0
    saw_import = imports_closed = False
    expanded_size = 0
    while i < len(parts):
        kind, raw = parts[i]
        i += 1
        query = False
        if kind == "name" and i < len(parts) and parts[i][0] == "(":
            # Feature queries test syntax only; never resolve a URL in a query.
            # After the import target, import_suffix validates the full suffix.
            prelude = pending_at_rule(pending)
            if prelude == "supports":
                query = True
            elif prelude == "import":
                significant = [(k, v) for k, v in pending if k not in ("space", "comment")]
                query = len(significant) >= 3 and significant[2][0] == "string"
        if not query and kind == "name" and i < len(parts) and parts[i][0] == "(":
            import_function = pending_at_rule(pending) == "import" and identifier(raw) in ("url", "layer")
            if ("\\" in raw and not import_function) or raw.lower() in ("image-set", "-webkit-image-set", "src", "image", "paint"):
                raise ValueError(f"Unsupported CSS function {raw}")
            if raw.lower() == "url" or (import_function and identifier(raw) == "url"):
                if pending_at_rule(pending) == "import" and (stack or len([k for k, _ in pending if k not in ("space", "comment")]) != 2):
                    raise ValueError("Resource function in @import media condition")
                i += 1
                path = []
                while i < len(parts) and parts[i][0] != ")":
                    path.append(parts[i][1])
                    i += 1
                if i == len(parts):
                    raise ValueError("Unterminated url()")
                i += 1
                ref = "".join(path).strip()
                if ref.startswith(("'", '"')) and ref[-1] == ref[0]:
                    ref = ref[1:-1]
                target = resolve(uri, ref)
                if pending_at_rule(pending) == "import" and len([k for k, _ in pending if k not in ("space", "comment")]) == 2:
                    pending.append(("string", '"' + target + '"'))
                else:
                    if target not in assets:
                        raise ValueError(f"Missing image/font {target}")
                    pending.append(("url", 'url("' + assets[target] + '")'))
                continue
        # Component-value braces in a custom property are data, not
        # selectors. Continue URL/function validation inside the value.
        if kind=="{" and ((stack and stack[-1]!="{") or custom_declaration(pending,bool(context and context[-1]=="property"))):
            stack.append("value{")
            pending.append((kind,raw))
            continue
        if kind=="}" and stack and stack[-1]=="value{":
            stack.pop()
            pending.append((kind,raw))
            continue
        if kind in ("(", "["):
            stack.append(kind)
        elif kind in (")", "]"):
            if not stack or stack.pop() != {")": "(", "]": "["}[kind]:
                raise ValueError("Mismatched CSS delimiter")
        elif kind in ("{", "}", ";") and (not stack or stack[-1] == "{"):
            content = [(k, v) for k, v in pending if k not in ("comment", "space")]
            text = "".join(v for _, v in pending)
            if content and content[0][0] == "@":
                rule = pending_at_rule(pending)
                if scoped and rule in ("keyframes", "font-face", "property"):
                    raise GlobalOnly()
                if rule == "import":
                    if stack or kind != ";" or imports_closed or len(content) < 3 or content[2][0] != "string":
                        raise ValueError("Use a top-level @import before style rules")
                    significant = [j for j, (k, _) in enumerate(pending) if k not in ("space", "comment")]
                    layer, supports, media = import_suffix(pending[significant[2]+1:])
                    child = load(resolve(uri, content[2][1][1:-1]))
                    expanded_size += len(child)
                    if expanded_size > 16 * 1024 * 1024:
                        raise ValueError("Stylesheet import expansion limit exceeded")
                    if layer is not None:
                        child = "@layer " + layer + "{" + child + "}"
                    if media is not None:
                        child = "@media " + media + "{" + child + "}"
                    if supports is not None:
                        child = "@supports " + supports + "{" + child + "}"
                    out.append(child)
                    saw_import = True
                    pending.clear()
                    continue
                if rule not in ("media", "supports", "layer", "font-face", "keyframes", "container", "property", "scope"):
                    raise ValueError(f"Unsupported CSS rule @{rule}")
                if rule=="supports":
                    at = next(j for j,(k,_) in enumerate(pending) if k=="@")
                    text = "".join(v for _,v in pending[:at+2]) + project_supports_condition(pending[at+2:])
                if rule=="scope":
                    if kind!="{":raise ValueError("@scope requires a block")
                    start,limit=scope_prelude(pending)
                    guard=COMPONENT_SCOPE_GUARD if scoped else False
                    # A generated global style sits in document head;
                    # Ladybyte's rootless scope instead belongs to the
                    # document root (or the retained outer component).
                    if start is not None:
                        start_text=selector(scope_selector_parts(start,"scope" in context),guard,logical=True,relative=True)
                        # Top-level author scopes in component files are
                        # not logically nested until the adapter wraps them.
                        # Match the inclusive component root too.
                        if scoped and "scope" not in context:
                            start_text=":is("+start_text.strip()+"):where(:scope, :scope *)"
                    else:start_text=":scope" if scoped or "scope" in context else ":root"
                    text="@scope ("+start_text.strip()+")"
                    if limit is not None:text+=" to ("+selector(scope_selector_parts(limit,True),guard,logical=True,relative=True).strip()+")"
            elif kind == "{":
                if not content:
                    raise ValueError("Missing CSS selector")
                if "keyframes" not in context:
                    authored_scope="scope" in context
                    guard=(COMPONENT_SCOPE_GUARD if authored_scope else True) if scoped and "style" not in context else False
                    text = selector(scope_selector_parts(pending,True) if authored_scope else pending,
                                    guard,logical=authored_scope,relative=authored_scope)
            if not stack and content and (saw_import or pending_at_rule(pending) != "layer" or kind != ";"):
                imports_closed = True
            if kind == "{":
                context.append(rule if content[0][0] == "@" else "style")
                stack.append(kind)
            if kind == "}" and (not stack or stack.pop() != "{"):
                raise ValueError("Unexpected }")
            if kind == "}":
                context.pop()
            out.extend((text, raw))
            pending.clear()
            continue
        pending.append((kind, raw))
    if stack or any(k not in ("space", "comment") for k, _ in pending):
        raise ValueError("Incomplete CSS rule")
    result = "".join(out)
    if len(result) > 16 * 1024 * 1024:
        raise ValueError("Stylesheet expansion limit exceeded")
    return result


def public_assets(config, root):
    spec = tomllib.loads(Path(config).read_text(encoding="utf-8-sig"))
    root = Path(root).resolve()
    defaults = spec.get("defaults", {})
    sheets, assets, images, files = {}, {}, {}, {}
    if not spec.get("package"):
        raise ValueError("Declare public resources in [[package]]")

    def select(pattern):
        if Path(pattern).anchor or ".." in Path(pattern).parts or "\\" in pattern:
            raise ValueError("Package patterns must be relative")
        # LBPack's terminal ** includes files at every depth.
        if pattern == "**" or pattern.endswith("/**"):
            pattern += "/*"
        return root.glob(pattern)

    for group in spec["package"]:
        mount = group.get("mount", defaults.get("mount", "app://"))
        if not mount.startswith(("app://", "builtin://")):
            continue
        if group.get("mount_policy", defaults.get("mount_policy")) == "manual":
            continue
        if not mount.endswith("/"):
            mount += "/"
        if "roots" in group or "root" in group or len(spec["resources"].get("roots", [])) > 1:
            raise ValueError("Web packages must use the single project resource root")
        prefix = group.get("prefix", "").rstrip("/")
        strip = group.get("strip_prefix", "").rstrip("/")
        paths = set()
        for pattern in group.get("include", ["**"]):
            paths.update(select(pattern))
        for pattern in group.get("exclude", []):
            paths.difference_update(select(pattern))
        for path in sorted(paths):
            if not path.is_file():
                continue
            if path.resolve() != path:
                raise ValueError(f"Web assets cannot follow resource links: {path.name}")
            ext = path.suffix.lower()
            if ext not in IMAGES and ext not in FONTS and ext != ".css":
                continue
            relative = path.relative_to(root).as_posix()
            if strip:
                if not relative.startswith(strip + "/"):
                    raise ValueError("strip_prefix mismatch: " + relative)
                relative = relative[len(strip) + 1:]
            uri = resolve("", mount + (prefix + "/" if prefix else "") + relative)
            if uri in sheets or uri in assets:
                raise ValueError(f"Duplicate mount {uri}")
            if ext == ".css":
                sheets[uri] = path.read_text(encoding="utf-8-sig")
                continue
            data = path.read_bytes()
            if (not data.startswith((IMAGES | FONTS)[ext])
                    or (ext == ".webp" and data[8:12] != b"WEBP")):
                raise ValueError(f"Invalid asset format {uri}")
            name = "assets/" + hashlib.sha256(data).hexdigest() + ext
            files[name] = data
            assets[uri] = name
            if ext in IMAGES:
                images[uri] = name

    return sheets, assets, images, files


def splash_markup(site, options):
    """Public startup assets intentionally bypass normal resource loading."""
    import html
    startup=site/"startup"
    if startup.is_symlink():raise ValueError("Linked startup output directory")
    for filename in ("logo.png","intro.webm"):
        (startup/filename).unlink(missing_ok=True)
    if not options or not options.get("enabled"):
        return ""
    startup.mkdir(parents=True,exist_ok=True)
    bg,fg=options["background"],options["foreground"]
    if not all(re.fullmatch(r"#[a-fA-F0-9]{6}",value) for value in (bg,fg)):
        raise ValueError("Invalid splash color")
    image=""
    video=""
    if options.get("image"):
        shutil.copyfile(options["image"],startup/"logo.png")
        image='<img id="lb-startup-poster" src="startup/logo.png" alt="">'
    if options.get("web_video"):
        shutil.copyfile(options["web_video"],startup/"intro.webm")
        # Assign src in the bootstrap only when motion is allowed. No audio.
        poster=' poster="startup/logo.png"' if image else ""
        video=f'<video id="lb-startup-video" data-src="startup/intro.webm" muted playsinline loop preload="none"{poster} hidden></video>'
    progress='<progress id="lb-startup-progress" max="1" aria-label="Loading progress"></progress>' if options.get("progress",True) else ""
    return (f'<section id="lb-startup" aria-label="Application startup" style="--lb-startup-background:{html.escape(bg)};--lb-startup-foreground:{html.escape(fg)}">'
            f'<div id="lb-startup-art">{image}{video}</div>{progress}'
            '<p id="lb-startup-message" aria-live="polite">Loading…</p></section>')


def icon_markup(site, options):
    site = Path(site)
    site.mkdir(parents=True, exist_ok=True)
    # Older builds generated every platform's assets under the public site.
    # Remove that owned directory and stage conversion next to the site instead.
    shutil.rmtree(site / ".ladybyte-icons", ignore_errors=True)
    options = options or {}
    web_icon = options.get("web")
    fallback = options.get("image")
    source = web_icon or fallback
    png_names = ("icon-16.png", "icon-32.png", "icon-180.png", "icon-192.png", "icon-512.png")
    favicon = '<link rel="icon" href="favicon.ico" sizes="any">'
    if not source or (Path(source).suffix.lower() == ".ico" and not fallback):
        for name in ("site.webmanifest", *png_names):
            (site / name).unlink(missing_ok=True)
        if not source:
            (site / "favicon.ico").unlink(missing_ok=True)
            return ""
        shutil.copyfile(source, site / "favicon.ico")
        return favicon

    import sys
    sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
    from icons import generate
    native_ico = Path(source).suffix.lower() == ".ico"
    raster_source = fallback if native_ico else source
    with tempfile.TemporaryDirectory(prefix="ladybyte-icons-", dir=site.parent) as temp:
        output = Path(temp)
        generate(raster_source, output)
        for name in ("favicon.ico", *png_names):
            shutil.copyfile(output / "web" / name, site / name)
    (site / "site.webmanifest").write_text(json.dumps({
        "name": "Ladybyte application", "short_name": "Ladybyte", "display": "standalone",
        "icons": [{"src": "icon-192.png", "sizes": "192x192", "type": "image/png"},
                  {"src": "icon-512.png", "sizes": "512x512", "type": "image/png"}]}, separators=(",", ":")))
    if native_ico:
        shutil.copyfile(source, site / "favicon.ico")
    # A browser can prefer the last matching rel=icon. Don't advertise a
    # fallback-generated PNG favicon over the explicitly configured ICO.
    png_favicon = '' if native_ico else '<link rel="icon" type="image/png" sizes="32x32" href="icon-32.png">'
    return (favicon + png_favicon
            + '<link rel="apple-touch-icon" sizes="180x180" href="icon-180.png">'
            + '<link rel="manifest" href="site.webmanifest">')


def package(config, root, site, *styles, splash=None, icons=None):
    site = Path(site)
    sheets, assets, images, files = public_assets(config, root)
    css, local, active = {}, {}, set()

    def load(uri):
        if uri not in sheets or uri in active:
            raise ValueError(f"Missing or circular stylesheet {uri}")
        if uri not in css:
            active.add(uri)
            try:
                css[uri] = translate(sheets[uri], uri, assets, load)
                try:
                    local[uri] = translate(sheets[uri], uri, assets, local.__getitem__, True)
                except (GlobalOnly, KeyError):
                    # An import of a global-only sheet is also global-only.
                    pass
            except ValueError as e:
                raise ValueError(f"{uri}: {e}") from e
            active.remove(uri)
        return css[uri]

    for uri in (*styles, *sheets):
        load(uri)
    directory = site / "assets"
    directory.mkdir(exist_ok=True, parents=True)
    for name, data in files.items():
        (site / name).write_bytes(data)
    for old in directory.iterdir():
        if re.fullmatch(r"[0-9a-f]{64}\.[a-z0-9]+", old.name) and "assets/" + old.name not in files:
            old.unlink()
    markup=splash_markup(site,splash)
    index=Path(__file__).with_name("index.html").read_text(encoding="utf-8")
    index = index.replace("<!-- LADYBYTE_SPLASH -->",markup)
    index = index.replace("<!-- LADYBYTE_ICON -->", icon_markup(site, icons))
    (site/"index.html").write_text(index,encoding="utf-8")
    shutil.copyfile(Path(__file__).with_name("dom.js"),site/"dom.js")
    shutil.copyfile(Path(__file__).with_name("storage.js"),site/"storage.js")
    manifest = {"css": css, "scoped": local, "images": images, "assets": assets, "global": styles}
    (site / "resources.json").write_text(json.dumps(manifest, sort_keys=True), encoding="utf8")


if __name__ == "__main__":
    try:
        import argparse
        parser=argparse.ArgumentParser()
        parser.add_argument("--splash-json",default="{}")
        parser.add_argument("--icons-json",default="{}")
        parser.add_argument("config")
        parser.add_argument("root")
        parser.add_argument("site")
        parser.add_argument("styles",nargs="*")
        args=parser.parse_args()
        package(args.config,args.root,args.site,*args.styles,splash=json.loads(args.splash_json),icons=json.loads(args.icons_json))
    except (ValueError, OSError, KeyError) as error:
        sys.exit(f"Ladybyte web resources: {error}")
