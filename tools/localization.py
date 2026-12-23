"""Host-side gettext workflow for tools/ladybyte."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import tomllib
from xml.sax.saxutils import escape


def run(*cmd, data=None):
    if verbose:
        print(*cmd, file=sys.stderr)
    try:
        return subprocess.run(cmd, input=data, stdout=subprocess.PIPE, check=True).stdout
    except FileNotFoundError as e:
        raise ValueError(f"Missing host tool {cmd[0]}. Install gettext or set PATH to the host build.") from e


def write(path, data):
    if isinstance(data, str):
        data = data.encode()
    if not path.exists() or path.read_bytes() != data:
        path.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as f:
            f.write(data)
        os.replace(f.name, path)


def extract(config, domain, default, pot, tmp):
    patterns = config.get("extraction", {})
    paths = patterns.get("sources", ["src/**/*.cpp", "src/**/*.cc", "src/**/*.h", "include/**/*.h"])
    paths += patterns.get("lbx", ["ui/**/*.lbx", "ui/**/*.lbxh"])
    inputs = []
    for path in sorted({p for pattern in paths for p in Path(".").glob(pattern) if p.is_file()}):
        name = path.as_posix()
        if '"' in name or "\n" in name:
            raise ValueError(f"Unsupported source path {path}")
        if path.suffix in (".lbx", ".lbxh"):
            inputs.append(run("lbxc", "./" + name, "--profile", "ladybyte", "--defer-conditional"))
        else:
            inputs.append(f'#line 1 "{name}"\n'.encode() + path.read_bytes())
    if not inputs:
        raise ValueError("No matching source files")
    source = b"\n\n".join(inputs)

    def scan(*keywords):
        return run("xgettext", "-LC++", "--from-code=UTF-8", "--force-po",
                   "--add-comments=TRANSLATORS:", "-k", *keywords, "-o", "-", "-", data=source).replace(b"charset=CHARSET", b"charset=UTF-8", 1)

    raw = tmp / "domain.pot"
    write(raw, scan("-ktrd:1c,2"))
    selected = tmp / "selected.pot"
    run(os.getenv("LADYBYTE_LBPO", "lbpo"), raw, domain, selected)
    parts = [selected]
    if default:
        basic = tmp / "basic.pot"
        write(basic, scan("-ktr:1", "-ktrc:1c,2", "-ktrn:1,2", "-ktrnc:1c,2,3"))
        parts.insert(0, basic)
    merged = run("msgcat", "--force-po", "--use-first", *parts)
    output = run(
        "msgattrib", "--force-po", "--no-obsolete", data=run("msguniq", "--force-po", data=merged))
    # Normalize only the volatile header emitted by xgettext.
    write(pot, re.sub(br'(?m)^"POT-Creation-Date: .*\n', b'', output, count=1))


def locale_parts(tag):
    match = re.fullmatch(r"([a-z]{2,3})(?:-([A-Z][a-z]{3}))?(?:-([A-Z]{2}|[0-9]{3}))?", tag)
    if not match:
        raise ValueError(f"Expected language[-Script][-REGION], got {tag}")
    return match.groups()


def inspect(po, missing_policy, fuzzy_policy):
    rows = {}
    missing = fuzzy = 0
    for line in run(os.getenv("LADYBYTE_LBPO", "lbpo"), po).decode().splitlines():
        context, source, value, plural, draft = line.split("\t")
        key = (bytes.fromhex(context).decode(), bytes.fromhex(source).decode())
        if draft == "1":
            fuzzy += 1
        elif not value:
            missing += 1
        else:
            rows[key] = (bytes.fromhex(value).decode(), plural == "1")
    if (missing and missing_policy == "error") or (fuzzy and fuzzy_policy == "error"):
        raise ValueError(f"{po}: {missing} missing, {fuzzy} fuzzy")
    return rows, dict(file=str(po), translated=len(rows), missing=missing, fuzzy=fuzzy)


def identifier(domain, context, source):
    # FNV-1a over the same UTF-8 identity used by the runtime.
    h = 14695981039346656037
    for byte in "\x04".join([domain, context, source]).encode():
        h = ((h ^ byte) * 1099511628211) & ((1 << 64) - 1)
    return h


def native(target, domain, tag, rows, out, ids, base=False):
    lang, script, region = locale_parts(tag)
    lines = []
    mapping = {}
    for (context, source), (value, plural) in sorted(rows.items()):
        if plural:
            raise ValueError(f"{source}: indexed plurals require MO. Use ICU plural patterns for native output.")
        h = identifier(domain, context, source)
        key = f"lb_{h:016x}" if target != "windows" else str(1 + h % 65534)
        identity = [domain, context, source]
        if ids.setdefault(key, identity) != identity:
            raise ValueError(f"Resource collision {key}: {identity} and {ids[key]}")
        mapping[key] = identity
        if any(ord(c) < 32 and c not in "\n\t" for c in value):
            raise ValueError(f"{source}: unsupported resource control character")
        if target == "windows":
            if "\r" in value or len(value.encode("utf-16-le")) // 2 > 4076:
                raise ValueError(f"{source}: unsupported Windows string length or carriage return")
            quoted = value.replace('\\', '\\\\').replace('"', '""').replace('\n', '\\n').replace('\t', '\\t')
            lines.append(f'  {key} L"lb_{h:016x}:{quoted}"')
        elif target == "android":
            encoded = escape(json.dumps(value, ensure_ascii=False))
            lines.append(f'  <string name="{key}" formatted="false">{encoded}</string>')
        else:
            lines.append(f'"{key}" = {json.dumps(value, ensure_ascii=False)};')
    body = "\n".join(lines) + "\n"
    if target == "android":
        if not re.fullmatch("[a-z][a-z0-9_]*", domain):
            raise ValueError("Android domains must use lowercase resource names")
        qualifier = "b+" + tag.replace("-", "+") if script or (region and region.isdigit()) else lang + ("-r" + region if region else "")
        folder = "values" if base else "values-" + qualifier
        path = out / "res" / folder / f"{domain}.xml"
        write(path, "<resources>\n" + body + "</resources>\n")
    elif target == "windows":
        path = out / tag / f"{domain}.rc"
        write(path, '#pragma code_page(65001)\nSTRINGTABLE\nBEGIN\n' + body + 'END\n')
        write(path.with_suffix(".h"), "".join(f"#define LB_{identifier(*v):016X} {k}\n" for k, v in mapping.items()))
    else:
        path = out / f"{tag}.lproj" / f"{domain}.strings"
        write(path, body)
    write(out / "maps" / f"{domain}-{tag}.json", json.dumps(mapping, ensure_ascii=False, sort_keys=True, indent=2))


def main(argv):
    global verbose
    parser = argparse.ArgumentParser(prog="ladybyte l10n")
    parser.add_argument("command", choices="extract init update validate status compile".split())
    parser.add_argument("--project", type=Path, default=Path.cwd())
    parser.add_argument("--domain")
    selection = parser.add_mutually_exclusive_group()
    selection.add_argument("--locale")
    selection.add_argument("--po-file", type=Path)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--missing", choices=["warning", "error"])
    parser.add_argument("--fuzzy", choices=["exclude", "error"])
    parser.add_argument("--target", choices="linux portable android ios macos windows".split(), default="linux")
    for flag in ["strict", "json", "verbose"]:
        parser.add_argument("--" + flag, action="store_true")
    args = parser.parse_args(argv)
    verbose = args.verbose
    os.chdir(args.project)
    manifest = Path("ladybyte.toml")
    config = tomllib.loads(manifest.read_text()).get("localization", {}) if manifest.exists() else {}
    validation = config.get("validation", {})
    missing = args.missing or validation.get("missing-translations", "warning")
    fuzzy = args.fuzzy or validation.get("fuzzy-translations", "exclude")
    if missing not in ("warning", "error") or fuzzy not in ("exclude", "error"):
        raise ValueError("Invalid [localization.validation] policy")
    if args.strict:
        missing = fuzzy = "error"
    default = config.get("default-domain", "application")
    domain = args.domain or default
    if not re.fullmatch("[a-zA-Z0-9_-]+", domain):
        raise ValueError("Invalid domain")
    folder = Path(config.get("source", "locales")) / domain
    pot = folder / "messages.pot"
    cmd = args.command
    if args.po_file and cmd != "compile":
        parser.error("--po-file requires compile")
    if args.locale:
        locale_parts(args.locale)
    if cmd == "init":
        if not args.locale:
            parser.error("init requires --locale")
        po = folder / (args.locale + ".po")
        if po.exists():
            raise FileExistsError(po)
        data = run("msginit", "--no-translator", "-i", pot, "-o", "-", "--locale",
                   args.locale.replace("-", "_") + ".UTF-8")
        if args.locale.split("-")[0] == "fa":
            data = data.replace(b"nplurals=INTEGER; plural=EXPRESSION;", b"nplurals=2; plural=(n > 1);", 1)
        write(po, data)
        return
    with tempfile.TemporaryDirectory() as work:
        tmp = Path(work)
        if cmd == "extract":
            return extract(config, domain, domain == default, pot, tmp)
        if args.po_file:
            files = [args.po_file]
        elif args.locale:
            files = [folder / (args.locale + ".po")]
        else:
            files = sorted(folder.glob("*.po"))
        if not files:
            raise ValueError(f"No PO catalogs under {folder}")
        out = args.output or Path("build/localization") / args.target
        reports, ids = [], {}
        for po in files:
            tag = po.stem
            lang, script, region = locale_parts(tag)
            if cmd == "update":
                run("msgmerge", "--update", "--backup=none", po, pot)
                continue
            po.read_text(encoding="utf-8")
            mo = tmp / "messages.mo"
            flags = ["--no-hash"] if args.target == "portable" else []
            run(os.getenv("LADYBYTE_MSGFMT", "msgfmt"), "--check", *flags, "-o", mo, po)
            rows, report = inspect(po, missing, fuzzy)
            reports.append(report)
            if cmd != "compile":
                continue
            if args.target in ("linux", "portable"):
                if script:
                    raise ValueError("POSIX script mapping unavailable for " + tag)
                root = out if args.target == "linux" else tmp / "data"
                write(root / tag.replace("-", "_") / "LC_MESSAGES" / (domain + ".mo"), mo.read_bytes())
            else:
                native(args.target, domain, tag, rows, out, ids)
                if args.target == "android" and tag == config.get("default-locale", "en-US"):
                    native(args.target, domain, tag, rows, out, ids, True)
        if cmd == "compile" and args.target == "portable":
            spec = tmp / "resources.toml"
            write(spec, f'[resources]\nroot="data"\n[[package]]\nname="{domain}"\ninclude=["**/*.mo"]\n')
            run("lbpack", "build", spec, "-o", tmp / "packed")
            write(out / (domain + ".lbp"), (tmp / "packed" / (domain + ".lbp")).read_bytes())
        if args.json:
            print(json.dumps(reports))
        else:
            for row in reports:
                print("{file}: {translated} translated, {missing} missing, {fuzzy} fuzzy".format(**row))
