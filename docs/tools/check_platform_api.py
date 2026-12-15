"""Audit Platform's public Doxygen inventory and canonical Breathe pages."""
from collections import Counter
from pathlib import Path
import re
import sys
import xml.etree.ElementTree as ET


DOCS = Path(__file__).resolve().parents[1]
HEADER_DIR = DOCS.parent / "modules/platform/include/ladybyte/app"
API = DOCS / "modules/platform/api"
NAMESPACE = "ladybyte::app"
PREFIX = "ladybyte/app/"

# Doxygen can represent using-declarations as aliases, foreign compounds or
# enums with no values. The named Core/Graphics definitions own their pages.
IMPORTS = {
    "DispatchContext": ("events/dispatcher.md", "core::events::DispatchContext"),
    "Publication": ("events/dispatcher.md", "core::events::Publication"),
    "Subscription": ("events/dispatcher.md", "core::events::Subscription"),
    "WakeTarget": ("events/dispatcher.md", "core::events::WakeTarget"),
    "Point": ("events/mouse.md", "graphics::Point"),
}

# Deleted copy operations have unnamed operands and carry no runtime return
# value. Check their declarations and description without requiring a return.
NO_RETURN = {f"{NAMESPACE}::Window::operator=(constWindow&)=delete"}

DIRECTIVE = re.compile(
    r"^```\{doxygen(\w+)\}\s+(ladybyte::app[^\n]*)\n([^\x60]*)```", re.M
)


def described(node):
    """Accept descriptive prose, including prose in structured Doxygen tags."""
    return any(
        len("".join(part.itertext()).split()) >= 3
        for tag in ("briefdescription", "detaileddescription")
        for part in node.findall(tag)
    )


def public_header(location):
    return (
        location is not None
        and location.get("file", "").startswith(PREFIX)
        and "/" not in location.get("file", "").removeprefix(PREFIX)
    )


def compounds(xml):
    for entry in ET.parse(xml / "index.xml").getroot():
        name = entry.findtext("name")
        if name != NAMESPACE and not name.startswith(NAMESPACE + "::"):
            continue
        if "::detail" in name:
            continue
        yield ET.parse(xml / (entry.get("refid") + ".xml")).find("compounddef")


def main():
    xml = DOCS / "_build/xml"
    pages = [*DOCS.glob("*.md"), *(
        page for folder in DOCS.iterdir()
        if folder.is_dir() and not folder.name.startswith(("_", "."))
        for page in folder.rglob("*.md")
    )]
    directives = {}
    counts = Counter()
    covered = Counter()
    errors = []
    used = Counter()
    seen = set()

    for page in pages:
        for kind, name, options in DIRECTIVE.findall(page.read_text(encoding="utf-8")):
            key = (kind, name.strip())
            directives.setdefault(key, []).append((page, options))

    def record(group, label, problems):
        counts[group] += 1
        if problems:
            errors.extend(f"{label}: {problem}" for problem in problems)
        else:
            covered[group] += 1

    def reference(kind, target, members=False):
        key = (kind, target)
        used[key] += 1
        matches = directives.get(key, [])
        if len(matches) != 1 or not matches[0][0].is_relative_to(API):
            return [f"expected one canonical Platform directive, found {len(matches)}"]
        if members and ":members:" not in matches[0][1].splitlines():
            return ["compound directive must render its public members"]
        return []

    payload_types = set()
    for compound in compounds(xml):
        owner = compound.findtext("compoundname")
        kind = compound.get("kind")
        if not public_header(compound.find("location")):
            continue
        is_type = kind in {"class", "struct"}
        payload = is_type and compound.find("./sectiondef/memberdef[name='category']") is not None
        if payload:
            payload_types.add(owner.rsplit("::", 1)[-1])
        problems = reference(kind, owner, members=True) if is_type else []
        record("event payloads" if payload else kind, owner, problems + (
            [] if described(compound) else ["missing description"]
        ))

        def template(node, label, problems):
            params = {
                p.findtext("declname") or p.findtext("type").rsplit(maxsplit=1)[-1]
                for p in node.findall("templateparamlist/param")
            }
            if params:
                documented = {p.text for p in node.findall(".//parameterlist[@kind='templateparam']//parametername")}
                missing = params - documented
                record("templates", label, problems + [f"missing @tparam {p}" for p in sorted(missing)])

        template(compound, owner, problems)
        for member in compound.findall("./sectiondef/memberdef"):
            name = member.findtext("name")
            member_kind = member.get("kind")
            member_id = member.get("id")
            if (member.get("prot") != "public" or
                    not public_header(member.find("location")) or
                    name in IMPORTS or name == "detail" or
                    member_kind == "friend" or member_id in seen):
                continue
            seen.add(member_id)
            signature = member.findtext("argsstring", "")
            identity = f"{owner}::{name}"
            label = identity + signature
            issues = list(problems)
            if kind == "namespace":
                target = identity + signature if member_kind == "function" and (
                    "function", identity + signature
                ) in directives else identity
                issues += reference(member_kind, target)
            if not described(member):
                issues.append("missing description")
            group = {"typedef": "type aliases", "variable": "public fields"}.get(member_kind, member_kind)
            if member_kind == "function":
                group = "member functions" if is_type else "functions"
                names = {param.findtext("declname") for param in member.findall("param")} - {None}
                documented = {p.text for p in member.findall(".//parameterlist[@kind='param']//parametername")}
                issues.extend(f"missing @param {p}" for p in sorted(names - documented))
                result = "".join(member.find("type").itertext()).strip()
                if (result not in {"", "void"} and re.sub(r"\s+", "", label) not in NO_RETURN and
                        member.find(".//simplesect[@kind='return']") is None):
                    issues.append("missing @return")
            template(member, label, issues)
            record(group, label, issues)
            for value in member.findall("enumvalue"):
                record("enumeration values", f"{identity}::{value.findtext('name')}", issues + (
                    [] if described(value) else ["missing description"]
                ))

    source = "\n".join(p.read_text(encoding="utf-8") for p in HEADER_DIR.glob("*.h"))
    variant = re.search(r"using Payload\s*=\s*std::variant<(.*?)>;", source, re.S)
    if variant:
        alternatives = {name.strip() for name in variant[1].split(",")}
        for name in sorted(alternatives - payload_types):
            errors.append(f"{NAMESPACE}::{name}: payload missing from the XML inventory")
    else:
        errors.append("Platform payload variant missing from the public headers")
    for name, (page, origin) in IMPORTS.items():
        note = (API / page).read_text(encoding="utf-8")
        valid = f"using {origin};" in source and f"`{name}`" in note
        record("type imports", f"{NAMESPACE}::{name}", [] if valid else ["missing import or owning API link"])

    for (kind, name), uses in used.items():
        if uses > 1:
            errors.append(f"{name}: {kind} directive matches {uses} declarations; qualify each overload")
    for kind, name in sorted(directives.keys() - used.keys()):
        errors.append(f"{name}: directive for unknown or noncanonical {kind}")

    if not counts["class"] or not counts["event payloads"]:
        errors.append("empty Platform XML inventory")
    for group, total in sorted(counts.items()):
        title = {"class": "classes", "struct": "structures", "enum": "enumerations"}.get(group, group)
        print(f"{title}: {covered[group]}/{total} ({covered[group] / total:.1%})")
    for error in errors:
        print(error, file=sys.stderr)
    return bool(errors)


if __name__ == "__main__":
    sys.exit(main())
