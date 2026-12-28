"""Write analysis/<module>.functions.json for the lift: function starts from the module's disassembly, with the
executable's gap seeds added, and starts inside the image's data directories dropped, as are the module's
"false_starts" in config/modules.json (starts that split a switch function and leave its cases unlifted). The
module's "missed_starts" there (functions reached only through pointers the disassembly does not follow) are added.

The executable reads analysis/functions_aug.json (augmented) and analysis/seeds_gaps.json; the DLLs read
analysis/<module>_functions.json from disasm32. Catalogs are derived from the player's own game, so they stay
under analysis/ (gitignored).

usage: python tools/make_origins_catalog.py [--module origins|msvcr100|msvcp100]
"""
import argparse
import json
from pathlib import Path

import pefile

ROOT = Path(__file__).resolve().parents[1]
ANALYSIS = ROOT / "analysis"
GAME = ROOT / "game_pc"
MODULES = {
    "origins": ("BatmanOrigins.exe", 0x400000, "functions_aug.json"),
    "msvcr100": ("msvcr100.dll", 0x78aa0000, "msvcr100_functions.json"),
    "msvcp100": ("msvcp100.dll", 0x78050000, "msvcp100_functions.json"),
    "physxloader": ("PhysXLoader.rebased.dll", 0x30000000, "physxloader_functions.json"),
    "ncharacter": ("NxCharacter.rebased.dll", 0x31000000, "ncharacter_functions.json"),
    "physxcooking": ("PhysXCooking.rebased.dll", 0x32000000, "physxcooking_functions.json"),
    "physxextensions": ("PhysXExtensions.rebased.dll", 0x33000000, "physxextensions_functions.json"),
    "physxcore": ("PhysXCore.rebased.dll", 0x34000000, "physxcore_functions.json"),
    "apexframework": ("ApexFrameworkCHECKED_x86.rebased.dll", 0x35000000, "apexframework_functions.json"),
    "apexclothing": ("APEX_ClothingCHECKED_x86.rebased.dll", 0x36000000, "apexclothing_functions.json"),
    "apexdestructible": ("APEX_DestructibleCHECKED_x86.rebased.dll", 0x37000000, "apexdestructible_functions.json"),
    "apexlegacy": ("APEX_LegacyCHECKED_x86.rebased.dll", 0x38000000, "apexlegacy_functions.json"),
    "apexparticles": ("APEX_ParticlesCHECKED_x86.rebased.dll", 0x39000000, "apexparticles_functions.json"),
    "apexturbulencefs": ("APEX_TurbulenceFSCHECKED_x86.rebased.dll", 0x3A000000, "apexturbulencefs_functions.json"),
    "apexframeworklegacy": ("APEX_Framework_Legacy_x86.rebased.dll", 0x3B000000, "apexframeworklegacy_functions.json"),
}


def as_int(value):
    return int(value, 0) if isinstance(value, str) else value


def declared_starts(name, key):
    """The module's false_starts or missed_starts from config/modules.json."""
    config = json.loads((ROOT / "config/modules.json").read_text(encoding="utf-8"))
    for spec in config["modules"]:
        if spec["name"] == name:
            return {as_int(a) for a in spec.get(key, [])}
    return set()


def data_ranges(file, base):
    pe = pefile.PE(str(GAME / file), fast_load=True)
    spans = []
    for entry in pe.OPTIONAL_HEADER.DATA_DIRECTORY:
        if entry.VirtualAddress and entry.Size and entry.name != "IMAGE_DIRECTORY_ENTRY_SECURITY":
            spans.append((base + entry.VirtualAddress, base + entry.VirtualAddress + entry.Size))
    pe.close()
    return spans


def build(name):
    file, base, source = MODULES[name]
    data = json.loads((ANALYSIS / source).read_text(encoding="utf-8"))
    rows = data["functions"] if isinstance(data, dict) else data
    starts = {as_int(r["address"]) for r in rows if r.get("entry_kind", "start") != "alias"}
    extents = sorted((as_int(r["address"]), as_int(r.get("end") or 0) or as_int(r["address"]) + 1) for r in rows)
    seed_file = {"origins": "seeds_gaps.json", "msvcr100": "seeds_msvcr100.json", "msvcp100": "seeds_msvcp100.json"}.get(name)
    if seed_file and (ANALYSIS / seed_file).exists():
        seeds = json.loads((ANALYSIS / seed_file).read_text(encoding="utf-8"))
        starts |= {as_int(s) for s in seeds}
    missed = declared_starts(name, "missed_starts") - starts
    starts |= missed
    spans = data_ranges(file, base)
    dropped = {a for a in starts if any(lo <= a < hi for lo, hi in spans)}
    starts -= dropped
    false = declared_starts(name, "false_starts") & starts
    starts -= false
    out = {"functions": [{"address": a} for a in sorted(starts)], "extents": [list(e) for e in extents]}
    (ANALYSIS / f"{name}.functions.json").write_text(json.dumps(out), encoding="utf-8")
    print(f"{name}: starts {len(starts)}, dropped inside data directories {len(dropped)}, false starts dropped {len(false)}, missed starts added {len(missed)}, extents {len(extents)}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--module", action="append", choices=sorted(MODULES), help="Default: all")
    args = parser.parse_args()
    for name in args.module or sorted(MODULES):
        build(name)


if __name__ == "__main__":
    main()
