"""Lift the pinned Batman: Arkham Origins executable to C.

The original image stays read-only under game_pc/ (the player's own unwrapped copy, gitignored). Generated C goes
to generated/ (gitignored). Modules come from config/modules.json; the catalog from tools/make_origins_catalog.py.

usage: python tools/lift_origins.py [--module origins]
"""
import argparse
import bisect
import hashlib
import json
from pathlib import Path
import struct
import sys

import pefile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "ext/x86-recomp-lifter/tools"))   # the lifter, a git submodule

from lift_game import collect_functions, emit_dispatch, emit_functions  # noqa: E402
from pe_rebase import rebase_image  # noqa: E402

ANALYSIS = ROOT / "analysis"
GAME = ROOT / "game_pc"


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def write_json(path, value):
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_suffix(path.suffix + ".tmp")
    temporary.write_text(json.dumps(value, indent=2) + "\n", encoding="utf-8")
    temporary.replace(path)


def code_address(pe, address):
    section = pe.get_section_by_rva(address - pe.OPTIONAL_HEADER.ImageBase)
    return section is not None and bool(section.Characteristics & 0x20000000)


def metadata_roots(pe):
    """Relocated pointers from data into code, exports, SafeSEH handlers and TLS callbacks: lift entries the
    catalog might miss."""
    base = pe.OPTIONAL_HEADER.ImageBase
    roots = {base + e.address for e in getattr(
        getattr(pe, "DIRECTORY_ENTRY_EXPORT", None), "symbols", [])
        if not e.forwarder and code_address(pe, base + e.address)}
    for block in getattr(pe, "DIRECTORY_ENTRY_BASERELOC", []):
        for relocation in block.entries:
            if relocation.type != 3:
                continue
            section = pe.get_section_by_rva(relocation.rva)
            if section is None or section.Characteristics & 0x20000000:
                continue
            raw = pe.get_data(relocation.rva, 4)
            if len(raw) != 4:
                raise ValueError("Truncated relocation pointer")
            pointer = struct.unpack("<I", raw)[0]
            if code_address(pe, pointer):
                roots.add(pointer)
    load_config = getattr(pe, "DIRECTORY_ENTRY_LOAD_CONFIG", None)
    if load_config:
        table = getattr(load_config.struct, "SEHandlerTable", 0)
        count = getattr(load_config.struct, "SEHandlerCount", 0)
        if count > 1000000:
            raise ValueError("Unreasonable SafeSEH table length")
        if count:
            raw = pe.get_data(table - base, count * 4)
            if len(raw) != count * 4:
                raise ValueError("Truncated SafeSEH table")
            for (rva,) in struct.iter_unpack("<I", raw):
                if not code_address(pe, base + rva):
                    raise ValueError(f"SafeSEH handler is not executable: {base + rva:#x}")
                roots.add(base + rva)
    tls = getattr(pe, "DIRECTORY_ENTRY_TLS", None)
    if tls and tls.struct.AddressOfCallBacks:
        table = tls.struct.AddressOfCallBacks - base
        for index in range(1024):
            raw = pe.get_data(table + index * 4, 4)
            if len(raw) != 4:
                raise ValueError("Truncated TLS callback table")
            address = struct.unpack("<I", raw)[0]
            if not address:
                break
            if not code_address(pe, address):
                raise ValueError("TLS callback outside code")
            roots.add(address)
        else:
            raise ValueError("Unterminated TLS callback table")
    return roots


def prepare(spec):
    rebase = spec.get("rebase_from")
    if rebase:
        # A DLL that shares its preferred base with another: rebase the original to the module's private base,
        # check that rebasing back reproduces the original bytes and that the result has the pinned hash.
        raw = (GAME / rebase["original"]).read_bytes()
        if digest(raw) != spec["sha256"]:
            raise ValueError(f"Original SHA-256 mismatch: {rebase['original']}")
        original_base = pefile.PE(data=raw, fast_load=True).OPTIONAL_HEADER.ImageBase
        image, _ = rebase_image(raw, int(spec["base"], 0))
        if rebase_image(image, original_base)[0] != raw:
            raise ValueError(f"Rebasing {spec['file']} back does not reproduce the original")
        if digest(image) != rebase["rebased_sha256"]:
            raise ValueError(f"Rebased SHA-256 mismatch: {spec['file']}")
        target = ROOT / "generated/input" / spec["file"]
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(image)
        return target, digest(image)
    source = GAME / spec["file"]
    raw = source.read_bytes()
    if digest(raw) != spec["sha256"]:
        raise ValueError(f"Original SHA-256 mismatch: {source}")
    pe = pefile.PE(data=raw, fast_load=True)
    if pe.FILE_HEADER.Machine != 0x14C or pe.OPTIONAL_HEADER.Magic != 0x10B:
        raise ValueError(f"Expected PE32 i386: {source}")
    if pe.OPTIONAL_HEADER.ImageBase != int(spec["base"], 0):
        raise ValueError("Image base differs from config/modules.json; rebase deliberately, not here")
    pe.close()
    target = ROOT / "generated/input" / spec["file"]
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(raw)
    return target, digest(raw)



def declared_jump_tables(spec):
    """Switch tables the decoder cannot bound itself, from config/modules.json: {table address: (first_index, count)}.
    A negative first_index is allowed (a dispatch that indexes below the table's start)."""
    tables = {}
    for row in spec.get("jump_tables", []):
        tables[int(row["address"], 0)] = (int(row["first_index"]), int(row["count"]))
    return tables

def lift(spec):
    directory = ROOT / "generated" / spec["name"]
    directory.mkdir(parents=True, exist_ok=True)
    write_json(directory / "report.json", {"status": "GENERATING"})
    binary, image_hash = prepare(spec)
    pe = pefile.PE(str(binary))
    roots = metadata_roots(pe)

    document = json.loads((ANALYSIS / f'{spec["name"]}.functions.json').read_text(encoding="utf-8"))
    rows = document["functions"]
    catalog = {r["address"] for r in rows}
    extents = sorted(tuple(e) for e in document.get("extents", []))
    exports = {pe.OPTIONAL_HEADER.ImageBase + e.address for e in getattr(
        getattr(pe, "DIRECTORY_ENTRY_EXPORT", None), "symbols", []) if not e.forwarder}
    starts = catalog | exports
    if extents:
        heads = [lo for lo, _ in extents]
        reach = []
        for _, hi in extents:
            reach.append(max(hi, reach[-1]) if reach else hi)

        def known_code(address):
            i = bisect.bisect_right(heads, address) - 1
            return address in starts or (i >= 0 and address < reach[i])

        dropped = {a for a in roots if not known_code(a)}
        roots -= dropped
        print(f'{spec["name"]}: {len(dropped)} metadata roots outside known code dropped', flush=True)
    print(f'{spec["name"]}: {len(roots)} metadata roots, {len(catalog)} catalog entries', flush=True)

    info, imports, decoder, functions, rejected = collect_functions(
        binary, [], (), label=spec["file"], compact=True,
        pointer_entries=roots | catalog, jump_tables=declared_jump_tables(spec))
    for module in getattr(pe, "DIRECTORY_ENTRY_DELAY_IMPORT", []):
        for symbol in module.imports:
            imports[symbol.address] = (module.dll.decode(),
                symbol.name.decode() if symbol.name else f"#{symbol.ordinal}")
    report = emit_functions(directory, imports, decoder, functions,
                            label=spec["file"], header_name="functions.h", chunk_prefix="functions")
    report.update(status="GENERATED", module=spec["file"],
                  original_sha256=spec["sha256"], image_sha256=image_hash,
                  metadata_roots=len(roots), rejected_entries=rejected,
                  dispatch_entries=[hex(a) for a in sorted(functions)])
    write_json(directory / "report.json", report)
    pe.close()
    print(f'{spec["name"]}: {len(functions)} functions generated, {len(rejected)} catalog entries rejected',
          flush=True)
    return report


def merge_dispatch(specs):
    entries, headers, module_lines = [], [], []
    for spec in specs:
        report = json.loads((ROOT / "generated" / spec["name"] / "report.json").read_text())
        if report.get("status") != "GENERATED":
            continue
        entries.extend(int(a, 0) for a in report["dispatch_entries"])
        headers.append(f'{spec["name"]}/functions.h')
        module_lines.append('{"%s", "%s", %su, %d, 0},' % (
            spec["file"], spec["file"], spec["base"], int(spec.get("exe", False))))
    if not entries:
        raise ValueError("No generated modules")
    emit_dispatch(ROOT / "generated/dispatch.c", entries, headers)
    (ROOT / "generated/modules.inc").write_text("\n".join(module_lines) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--module", action="append", help="Module name from config/modules.json")
    args = parser.parse_args()
    specs = json.loads((ROOT / "config/modules.json").read_text())["modules"]
    known = {m["name"] for m in specs}
    if args.module and set(args.module) - known:
        parser.error("Unknown module: " + ", ".join(sorted(set(args.module) - known)))
    selected = [m for m in specs if not args.module or m["name"] in args.module]
    for spec in selected:
        lift(spec)
    merge_dispatch(specs)


if __name__ == "__main__":
    main()
