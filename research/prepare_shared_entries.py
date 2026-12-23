import re
from pathlib import Path

owners = {
    "0003A270": ["0003A2CC"],
    "0007FF68": ["0007FF9B"],
    "00081B1B": ["00081B41", "00081B44", "00081FDC", "00081FF7"],
    "000853B9": ["000853CD"],
    "00085C16": ["00085C3E"],
    "00088657": ["000886A4"],
    "000886BC": ["0008870D"],
    "001608C0": ["001608D0"],
}
def prepare_shared_entries(src, dst):
    """Reuse the eight complete owners. Each alternate entry skips the owner prologue."""
    dispatch = (src / "recomp_dispatch.c").read_text()
    stubs = (src / "recomp_stubs_unresolved.c").read_text()
    aliases = sorted(alias for group in owners.values() for alias in group)
    for alias in aliases:
        stubs, count = re.subn(r"^void sub_" + alias + r"\(void\) \{[^\n]*\}\n", "", stubs, flags=re.M)
        if count != 1 or f"0x{alias}u," in dispatch:
            raise SystemExit(f"Unexpected stub or dispatch state for {alias}")

    pattern = re.compile(r"^    \{ 0x([0-9A-F]{8})u, \(recomp_func_t\)[A-Za-z0-9_]+ \},$", re.M)
    entries = [(m[1], m[0]) for m in pattern.finditer(dispatch)]
    if not entries:
        raise SystemExit("Empty dispatch")
    entries.extend((a, f"    {{ 0x{a}u, (recomp_func_t)sub_{a} }},") for a in aliases)
    matches = list(pattern.finditer(dispatch))
    start, end = matches[0].start(), matches[-1].end()
    if dispatch[start:end].count("\n") != len(matches)-1:
        raise SystemExit(repr([line for line in dispatch[start:end].splitlines() if not pattern.fullmatch(line)][:10]))
    dispatch = dispatch[:start] + "\n".join(row for _, row in sorted(entries)) + dispatch[end:]

    changes = {}
    seen = set()
    for f in src.glob("recomp_0*.c"):
        source = f.read_text()
        for owner, group in owners.items():
            signature = f"void sub_{owner}(void)\n{{"
            if signature not in source:
                continue
            if owner in seen or source.count(signature) != 1:
                raise SystemExit(f"Ambiguous owner {owner}")
            seen.add(owner)
            start = source.index(signature)
            end = source.index("\n}", start) + 2
            body = source[start:end]
            insertion = body.index(f"\nloc_{owner}:")
            for alias in group:
                if body.count(f"\nloc_{alias}:") != 1:
                    raise SystemExit(f"Missing or ambiguous owner label {alias}")
            result = [f"static void shared_{owner}(uint32_t guest_entry)"]
            prologue = body[len(signature.splitlines()[0]):insertion]
            prologue = prologue.replace(f"g_current_guest_function = 0x{owner}u;", "g_current_guest_function = guest_entry;")
            result.append(prologue)
            for alias in group:
                result.append(f"\n    if (guest_entry == 0x{alias}u) {{")
                if "uint32_t ebp =" in prologue:
                    result.append("\n        ebp = g_seh_ebp;")
                result.append(f"\n        goto loc_{alias};\n    }}")
            result.append(body[insertion:])
            for entry in (owner, *group):
                result.append(f"\n\nvoid sub_{entry}(void)\n{{\n    shared_{owner}(0x{entry}u);\n}}")
            source = source[:start] + "".join(result) + source[end:]
            changes[f.name] = source

    if seen != owners.keys():
        raise SystemExit(f"Missing owners: {owners.keys()-seen}")
    if len({key for key, _ in entries}) != len(entries):
        raise SystemExit("Duplicate guest dispatch entry")
    dispatch, count = re.subn(r"static const size_t g_recomp_table_size = [0-9]+;",
        "static const size_t g_recomp_table_size = sizeof(g_recomp_table) / sizeof(g_recomp_table[0]);",
        dispatch)
    if count != 1:
        raise SystemExit("Unexpected dispatch size")
    changes["recomp_dispatch.c"] = dispatch
    changes["recomp_stubs_unresolved.c"] = stubs
    dst.mkdir(exist_ok=True)
    for name, source in changes.items():
        path = dst / name
        if not path.exists() or path.read_text() != source:
            path.write_text(source)
    return sorted(changes)
