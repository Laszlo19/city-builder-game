#!/usr/bin/env python3
"""
Module validator for the city builder.

Loads every module in a Modules/ folder (as a folder OR a .zip archive), resolves
dependencies the same way the game would, and checks all content against the
schemas and against what the loaded modules actually provide.

Usage:
    python tools/validate.py                      # validate ./Modules
    python tools/validate.py --disable Crime      # simulate removing a module
    python tools/validate.py --strict             # treat warnings as errors
    python tools/validate.py --skip-assets        # ignore missing meshes/icons
    python tools/validate.py --core-only          # zero-module boot test
    python tools/validate.py path/to/Modules

Requires: pip install jsonschema
"""
from __future__ import annotations

import argparse
import difflib
import json
import struct
import sys
import zipfile
from dataclasses import dataclass, field
from pathlib import Path, PurePosixPath

try:
    from jsonschema import Draft202012Validator
except ImportError:
    sys.exit("This tool needs the jsonschema package:  pip install jsonschema")

ROOT = Path(__file__).resolve().parent.parent
SCHEMA_DIR = ROOT / "schemas"


# --------------------------------------------------------------------------- #
# Reporting
# --------------------------------------------------------------------------- #
class Report:
    def __init__(self) -> None:
        self.errors: list[str] = []
        self.warnings: list[str] = []
        self.notes: list[str] = []

    def error(self, where: str, msg: str) -> None:
        self.errors.append(f"ERROR  {where}: {msg}")

    def warn(self, where: str, msg: str) -> None:
        self.warnings.append(f"WARN   {where}: {msg}")

    def note(self, where: str, msg: str) -> None:
        self.notes.append(f"NOTE   {where}: {msg}")


def did_you_mean(word: str, options) -> str:
    match = difflib.get_close_matches(word, list(options), n=1, cutoff=0.6)
    return f" Did you mean '{match[0]}'?" if match else ""


def version_tuple(v: str) -> tuple[int, ...]:
    return tuple(int(p) for p in v.split("."))


# --------------------------------------------------------------------------- #
# Module sources: a folder and a zip look the same to everything else
# --------------------------------------------------------------------------- #
class Source:
    label: str

    def exists(self, rel: str) -> bool: ...
    def read_text(self, rel: str) -> str: ...
    def list_dir(self, rel: str) -> list[str]: ...

    def read_json(self, rel: str, report: Report):
        try:
            return json.loads(self.read_text(rel))
        except json.JSONDecodeError as e:
            report.error(f"{self.label}/{rel}", f"invalid JSON at line {e.lineno}, column {e.colno}: {e.msg}")
            return None


    def read_bytes(self, rel: str) -> bytes: ...


class FolderSource(Source):
    def __init__(self, path: Path) -> None:
        self.path = path
        self.label = path.name

    def exists(self, rel: str) -> bool:
        return (self.path / rel).is_file()

    def read_text(self, rel: str) -> str:
        return (self.path / rel).read_text(encoding="utf-8")

    def read_bytes(self, rel: str) -> bytes:
        return (self.path / rel).read_bytes()

    def list_dir(self, rel: str) -> list[str]:
        d = self.path / rel
        return sorted(f"{rel}/{p.name}" for p in d.iterdir() if p.is_file()) if d.is_dir() else []


class ZipSource(Source):
    def __init__(self, path: Path) -> None:
        self.zip = zipfile.ZipFile(path)
        self.label = path.name
        names = self.zip.namelist()
        # Allow archives that wrap everything in a single top folder.
        tops = {n.split("/", 1)[0] for n in names if "/" in n}
        self.prefix = f"{tops.pop()}/" if len(tops) == 1 and "manifest.json" not in names else ""
        self.files = {n[len(self.prefix):] for n in names if n.startswith(self.prefix) and not n.endswith("/")}

    def exists(self, rel: str) -> bool:
        return rel in self.files

    def read_text(self, rel: str) -> str:
        return self.zip.read(self.prefix + rel).decode("utf-8")

    def read_bytes(self, rel: str) -> bytes:
        return self.zip.read(self.prefix + rel)

    def list_dir(self, rel: str) -> list[str]:
        return sorted(f for f in self.files if str(PurePosixPath(f).parent) == rel)


# --------------------------------------------------------------------------- #
# Loaded state
# --------------------------------------------------------------------------- #
@dataclass
class Module:
    id: str
    version: str
    manifest: dict
    source: Source
    enabled: bool = True
    why_disabled: str = ""


@dataclass
class Registry:
    behaviors: dict[str, tuple[str, Draft202012Validator]] = field(default_factory=dict)
    coverage_types: dict[str, str] = field(default_factory=dict)
    resources: dict[str, str] = field(default_factory=dict)
    networks: dict[str, tuple[str, dict]] = field(default_factory=dict)  # id -> (module, def)
    citizen_columns: dict[str, str] = field(default_factory=dict)        # column -> module
    tools: list[tuple[Module, dict]] = field(default_factory=list)
    tabs: dict[str, str] = field(default_factory=dict)            # tab id -> module
    building_ids: dict[str, str] = field(default_factory=dict)    # building id -> file
    segment_ids: dict[str, str] = field(default_factory=dict)     # segment id -> file
    english: dict[str, str] = field(default_factory=dict)         # merged en strings


def load_schema(name: str) -> Draft202012Validator:
    return Draft202012Validator(json.loads((SCHEMA_DIR / name).read_text(encoding="utf-8")))


def schema_errors(validator: Draft202012Validator, data, where: str, report: Report) -> bool:
    ok = True
    for err in sorted(validator.iter_errors(data), key=lambda e: list(e.path)):
        path = "/".join(str(p) for p in err.path) or "(root)"
        msg = err.message
        if err.validator == "additionalProperties":
            # Suggest the closest known field for typos.
            known = err.schema.get("properties", {}).keys()
            extra = [k for k in err.instance if k not in known]
            msg += "".join(did_you_mean(k, known) for k in extra)
        report.error(where, f"{path}: {msg}")
        ok = False
    return ok


# --------------------------------------------------------------------------- #
# Steps
# --------------------------------------------------------------------------- #
def discover(modules_dir: Path, report: Report) -> dict[str, Module]:
    manifest_v = load_schema("manifest.schema.json")
    found: dict[str, Module] = {}
    for entry in sorted(modules_dir.iterdir()):
        if entry.is_dir() and (entry / "manifest.json").is_file():
            src: Source = FolderSource(entry)
        elif entry.suffix == ".zip":
            src = ZipSource(entry)
            if not src.exists("manifest.json"):
                report.error(entry.name, "archive has no manifest.json")
                continue
        else:
            continue
        man = src.read_json("manifest.json", report)
        if man is None or not schema_errors(manifest_v, man, f"{src.label}/manifest.json", report):
            continue
        if man["id"] in found:
            report.error(src.label, f"duplicate module id '{man['id']}' (also in {found[man['id']].source.label})")
            continue
        found[man["id"]] = Module(man["id"], man["version"], man, src)
    return found


def resolve(mods: dict[str, Module], disabled: set[str], report: Report) -> list[Module]:
    for name in disabled:
        if name in mods:
            mods[name].enabled, mods[name].why_disabled = False, "disabled on command line"
        else:
            report.warn("--disable", f"no module named '{name}'")

    # Disable anything whose required dependencies are missing, repeating
    # until nothing changes (so removal cascades: no Crime -> no Police).
    changed = True
    while changed:
        changed = False
        for m in mods.values():
            if not m.enabled:
                continue
            for dep, req in m.manifest.get("dependencies", {}).items():
                need = req.removeprefix(">=")
                d = mods.get(dep)
                problem = (
                    f"requires '{dep}', which is not installed" if d is None else
                    f"requires '{dep}', which is disabled ({d.why_disabled})" if not d.enabled else
                    f"requires '{dep}' {req}, but {d.version} is installed"
                    if version_tuple(d.version) < version_tuple(need) else None
                )
                if problem:
                    m.enabled, m.why_disabled, changed = False, problem, True
                    break

    if "Core" not in mods or not mods["Core"].enabled:
        report.error("Core", "the Core module is missing or disabled; nothing can load")
        return []

    for m in mods.values():
        if not m.enabled and m.why_disabled != "disabled on command line":
            report.warn(m.source.label, f"module disabled: {m.why_disabled}")

    # Load order: dependencies (required + optional, if present) come first.
    enabled = {k: m for k, m in mods.items() if m.enabled}
    order: list[Module] = []
    state: dict[str, int] = {}  # 1 = visiting, 2 = done

    def visit(mid: str, chain: list[str]) -> None:
        if state.get(mid) == 2:
            return
        if state.get(mid) == 1:
            report.error(mid, "dependency cycle: " + " -> ".join(chain + [mid]))
            return
        state[mid] = 1
        man = enabled[mid].manifest
        for dep in [*man.get("dependencies", {}), *man.get("optionalDependencies", {})]:
            if dep in enabled:
                visit(dep, chain + [mid])
        state[mid] = 2
        order.append(enabled[mid])

    for mid in sorted(enabled, key=lambda k: (k != "Core", k)):
        visit(mid, [])
    return order


def register(order: list[Module], reg: Registry, report: Report) -> None:
    for m in order:
        provides = m.manifest.get("provides", {})
        for name, rel in provides.get("behaviors", {}).items():
            where = f"{m.source.label}/manifest.json"
            if name in reg.behaviors:
                report.error(where, f"behavior '{name}' is already provided by {reg.behaviors[name][0]}")
                continue
            if not m.source.exists(rel):
                report.error(where, f"behavior '{name}' schema file not found: {rel}")
                continue
            data = m.source.read_json(rel, report)
            if data is not None:
                reg.behaviors[name] = (m.id, Draft202012Validator(data))
        for kind, table in (("coverageTypes", reg.coverage_types), ("resources", reg.resources)):
            for item in provides.get(kind, []):
                if item in table:
                    report.error(f"{m.source.label}/manifest.json", f"{kind} '{item}' already provided by {table[item]}")
                table[item] = m.id
        where = f"{m.source.label}/manifest.json"
        for net in provides.get("networkTypes", []):
            if net["id"] in reg.networks:
                report.error(where, f"network type '{net['id']}' already provided by {reg.networks[net['id']][0]}")
            reg.networks[net["id"]] = (m.id, net)
        for col, spec in provides.get("citizenColumns", {}).items():
            if col in reg.citizen_columns:
                report.error(where, f"citizen column '{col}' already added by {reg.citizen_columns[col]}")
            reg.citizen_columns[col] = m.id
            if spec["type"] == "enum" and "default" in spec and spec["default"] not in spec["values"]:
                report.error(where, f"citizen column '{col}': default '{spec['default']}' is not one of {spec['values']}")
        for tool in provides.get("tools", []):
            reg.tools.append((m, tool))
        if m.source.exists("localization/en.json"):
            en = m.source.read_json("localization/en.json", report) or {}
            for key, text in en.get("Translations", {}).items():
                if key in reg.english:
                    report.warn(f"{m.source.label}/localization/en.json", f"string key '{key}' overrides an earlier module")
                reg.english[key] = text
        else:
            report.warn(m.source.label, "no localization/en.json")


def check_key(key: str | None, where: str, reg: Registry, report: Report) -> None:
    if key and key not in reg.english:
        report.error(where, f"localization key '{key}' not found in any loaded en.json.{did_you_mean(key, reg.english)}")


CHECK_ASSETS = True


def check_asset(m: Module, rel: str, where: str, report: Report) -> None:
    if CHECK_ASSETS and not m.source.exists(rel):
        report.warn(where, f"asset not found: {rel} (the game will show a placeholder)")


# --------------------------------------------------------------------------- #
# Asset budgets: triangle counts, LOD count, texture sizes (glTF/GLB + PNG)
# --------------------------------------------------------------------------- #
BUDGETS: dict = {}


def png_size(data: bytes):
    if data[:8] == b"\x89PNG\r\n\x1a\n" and data[12:16] == b"IHDR":
        return struct.unpack(">II", data[16:24])
    return None


def inspect_gltf(m: "Module", rel: str):
    """Returns (triangles, [texture sizes]) or None if the file can't be read."""
    raw = m.source.read_bytes(rel)
    binchunk = b""
    if raw[:4] == b"glTF":
        length = struct.unpack("<I", raw[8:12])[0]
        off, doc = 12, None
        while off < min(length, len(raw)):
            clen, ctype = struct.unpack("<II", raw[off:off + 8])
            chunk = raw[off + 8:off + 8 + clen]
            if ctype == 0x4E4F534A:
                doc = json.loads(chunk.decode("utf-8"))
            elif ctype == 0x004E4942:
                binchunk = chunk
            off += 8 + clen
        if doc is None:
            return None
    else:
        doc = json.loads(raw.decode("utf-8"))
    acc = doc.get("accessors", [])
    tris = 0
    for mesh in doc.get("meshes", []):
        for prim in mesh.get("primitives", []):
            if prim.get("mode", 4) != 4:
                continue
            if "indices" in prim:
                tris += acc[prim["indices"]]["count"] // 3
            elif "POSITION" in prim.get("attributes", {}):
                tris += acc[prim["attributes"]["POSITION"]]["count"] // 3
    sizes = []
    base = str(PurePosixPath(rel).parent)
    for img in doc.get("images", []):
        data = b""
        if "uri" in img and not img["uri"].startswith("data:"):
            p = f"{base}/{img['uri']}" if base != "." else img["uri"]
            if m.source.exists(p):
                data = m.source.read_bytes(p)[:32]
        elif "bufferView" in img and binchunk:
            bv = doc["bufferViews"][img["bufferView"]]
            start = bv.get("byteOffset", 0)
            data = binchunk[start:start + 32]
        if (sz := png_size(data)):
            sizes.append(sz)
    return tris, sizes


def check_budget(m: "Module", b: dict, where: str, report: "Report") -> None:
    if not BUDGETS or b.get("isPlaceholder"):
        return
    cat = b.get("assetCategory", "building")
    budget = BUDGETS["categories"].get(cat)
    if not budget:
        return
    meshes = [b["mesh"], *b.get("lods", [])]
    if len(meshes) < budget["minLods"]:
        report.warn(where, f"{len(meshes)} LOD level(s); '{cat}' assets need at least {budget['minLods']} "
                           f"(mesh + {budget['minLods'] - 1} in 'lods')")
    prev = None
    for i, rel in enumerate(meshes):
        if not m.source.exists(rel):
            continue
        try:
            info = inspect_gltf(m, rel)
        except (ValueError, KeyError, IndexError, struct.error) as e:
            report.error(where, f"can't read {rel}: {e}")
            continue
        if info is None:
            continue
        tris, sizes = info
        if i == 0 and tris > budget["maxTrianglesLod0"]:
            report.warn(where, f"{rel}: {tris:,} triangles, budget for '{cat}' is {budget['maxTrianglesLod0']:,}")
        if prev is not None and tris > prev * BUDGETS.get("lodTriangleRatio", 0.5) * 1.25:
            report.warn(where, f"{rel}: LOD{i} has {tris:,} triangles, barely fewer than LOD{i-1} ({prev:,})")
        prev = tris
        for w, h in sizes:
            if max(w, h) > budget["maxTextureSize"]:
                report.warn(where, f"{rel}: texture {w}x{h} exceeds {budget['maxTextureSize']} for '{cat}'")


def check_content(order: list[Module], reg: Registry, report: Report) -> int:
    tabs_v = load_schema("tabs.schema.json")
    building_v = load_schema("building.schema.json")
    segment_v = load_schema("segment.schema.json")
    count = 0
    seg_count = 0

    # Tabs first, so buildings in any module can refer to any tab.
    pending_parents: list[tuple[str, str, str]] = []
    for m in order:
        rel = "ui/tabs.json"
        if not m.source.exists(rel):
            continue
        where = f"{m.source.label}/{rel}"
        data = m.source.read_json(rel, report)
        if data is None or not schema_errors(tabs_v, data, where, report):
            continue
        for tab in data["tabs"]:
            if not tab["id"].startswith(m.id + "."):
                report.error(where, f"tab id '{tab['id']}' must start with '{m.id}.'")
            if tab["id"] in reg.tabs:
                report.error(where, f"tab '{tab['id']}' already defined by {reg.tabs[tab['id']]}")
            reg.tabs[tab["id"]] = m.id
            check_key(tab["nameKey"], where, reg, report)
            check_asset(m, tab["icon"], where, report)
            if "parent" in tab:
                pending_parents.append((where, tab["id"], tab["parent"]))
    for m, tool in reg.tools:
        where = f"{m.source.label}/manifest.json"
        if not tool["id"].startswith(m.id + "."):
            report.error(where, f"tool id '{tool['id']}' must start with '{m.id}.'")
        check_key(tool["nameKey"], where, reg, report)
        check_asset(m, tool["icon"], where, report)
        if "tab" in tool and tool["tab"] not in reg.tabs:
            report.error(where, f"tool '{tool['id']}' uses unknown tab '{tool['tab']}'.{did_you_mean(tool['tab'], reg.tabs)}")
    for net_id, (mid, net) in reg.networks.items():
        if net["kind"] == "distribution":
            res = net.get("resource")
            if not res:
                report.error(f"{mid}/manifest.json", f"distribution network '{net_id}' needs a 'resource'")
            elif res not in reg.resources:
                report.error(f"{mid}/manifest.json", f"network '{net_id}' carries unknown resource '{res}'.{did_you_mean(res, reg.resources)}")

    for where, tid, parent in pending_parents:
        if parent not in reg.tabs:
            report.error(where, f"tab '{tid}' has unknown parent '{parent}'.{did_you_mean(parent, reg.tabs)}")

    for m in order:
        for rel in m.source.list_dir("buildings"):
            if not rel.endswith(".json"):
                continue
            where = f"{m.source.label}/{rel}"
            b = m.source.read_json(rel, report)
            if b is None or not schema_errors(building_v, b, where, report):
                continue
            bid = b["id"]
            loaded = {o.id for o in order}
            declared = set(m.manifest.get("dependencies", {})) | set(m.manifest.get("optionalDependencies", {}))
            undeclared = [r for r in b.get("requires", []) if r not in declared]
            if undeclared:
                report.error(where, f"requires {undeclared} but the manifest doesn't list them in dependencies "
                                    f"or optionalDependencies (needed for load order)")
                continue
            missing = [r for r in b.get("requires", []) if r not in loaded]
            if missing:
                report.note(where, f"'{bid}' skipped: needs {', '.join(missing)}, not loaded")
                continue
            pl = b.get("placement", {})
            for lo, hi in (("minSlope", "maxSlope"), ("minElevation", "maxElevation")):
                if lo in pl and hi in pl and pl[lo] > pl[hi]:
                    report.error(where, f"placement: {lo} ({pl[lo]}) is greater than {hi} ({pl[hi]})")
            count += 1
            if not bid.startswith(m.id + "."):
                report.error(where, f"id '{bid}' must start with '{m.id}.'")
            if bid in reg.building_ids:
                report.error(where, f"id '{bid}' already used in {reg.building_ids[bid]}")
            reg.building_ids[bid] = where
            if b["tab"] not in reg.tabs:
                report.error(where, f"unknown tab '{b['tab']}'.{did_you_mean(b['tab'], reg.tabs)}")
            check_key(b["nameKey"], where, reg, report)
            check_key(b.get("descriptionKey"), where, reg, report)
            check_asset(m, b["mesh"], where, report)
            for lod in b.get("lods", []):
                check_asset(m, lod, where, report)
            check_budget(m, b, where, report)
            check_asset(m, b["icon"], where, report)

            for name, params in b["behaviors"].items():
                if name not in reg.behaviors:
                    report.error(where, f"unknown behavior '{name}'.{did_you_mean(name, reg.behaviors)}")
                    continue
                schema_errors(reg.behaviors[name][1], params, f"{where} behaviors/{name}", report)
                if name == "Coverage" and params.get("provides") not in reg.coverage_types:
                    report.warn(where, f"coverage type '{params.get('provides')}' is not provided by any loaded module; "
                                       f"this building will provide nothing.{did_you_mean(str(params.get('provides')), reg.coverage_types)}")
                if name == "Workplace" and params.get("education", "none") != "none" \
                        and "education" not in reg.citizen_columns:
                    report.note(where, "education requirement ignored: no loaded module adds the 'education' citizen column")
                if name in ("Consumes", "Produces"):
                    for res in params:
                        if res not in reg.resources:
                            report.note(where, f"{name} '{res}' ignored: no loaded module provides it")

    # Segments: drawable network pieces (roads, tracks, power lines, pipes).
    for m in order:
        declared = set(m.manifest.get("dependencies", {})) | set(m.manifest.get("optionalDependencies", {}))
        loaded = {o.id for o in order}
        for rel in m.source.list_dir("segments"):
            if not rel.endswith(".json"):
                continue
            where = f"{m.source.label}/{rel}"
            s = m.source.read_json(rel, report)
            if s is None or not schema_errors(segment_v, s, where, report):
                continue
            sid = s["id"]
            undeclared = [r for r in s.get("requires", []) if r not in declared]
            if undeclared:
                report.error(where, f"requires {undeclared} but the manifest doesn't list them in dependencies "
                                    f"or optionalDependencies (needed for load order)")
                continue
            missing = [r for r in s.get("requires", []) if r not in loaded]
            if missing:
                report.note(where, f"'{sid}' skipped: needs {', '.join(missing)}, not loaded")
                continue
            pl = s.get("placement", {})
            if "minElevation" in pl and "maxElevation" in pl and pl["minElevation"] > pl["maxElevation"]:
                report.error(where, f"placement: minElevation ({pl['minElevation']}) is greater than "
                                    f"maxElevation ({pl['maxElevation']})")
            seg_count += 1
            if not sid.startswith(m.id + "."):
                report.error(where, f"id '{sid}' must start with '{m.id}.'")
            if sid in reg.building_ids or sid in reg.segment_ids:
                report.error(where, f"id '{sid}' already used in {reg.building_ids.get(sid) or reg.segment_ids[sid]}")
            reg.segment_ids[sid] = where
            if "tab" in s and s["tab"] not in reg.tabs:
                report.error(where, f"unknown tab '{s['tab']}'.{did_you_mean(s['tab'], reg.tabs)}")
            check_key(s["nameKey"], where, reg, report)
            check_key(s.get("descriptionKey"), where, reg, report)

            net = s["network"]
            if net not in reg.networks:
                report.error(where, f"unknown network '{net}'; no loaded module provides it."
                                    f"{did_you_mean(net, reg.networks)}")
            else:
                kind = reg.networks[net][1]["kind"]
                block = "transport" if kind == "transport" else "distribution"
                other = "distribution" if kind == "transport" else "transport"
                if block not in s:
                    report.error(where, f"network '{net}' is a {kind} network, so this segment needs a "
                                        f"'{block}' block")
                if other in s:
                    report.error(where, f"network '{net}' is a {kind} network; remove the '{other}' block")
                if kind == "transport" and "transport" in s:
                    t = s["transport"]
                    has_count, has_layout = "lanes" in t, "laneLayout" in t
                    if has_count and has_layout:
                        report.error(where, "transport has both 'lanes' and 'laneLayout'; use the aggregate "
                                            "count OR the per-lane layout, not both")
                    elif not has_count and not has_layout:
                        report.error(where, "transport needs either 'lanes' (aggregate count) or 'laneLayout' "
                                            "(per-lane layout)")
                    if has_layout and not any(l["type"] in ("vehicle", "track", "bicycle")
                                              for l in t["laneLayout"]):
                        report.warn(where, "laneLayout has no travel lane (vehicle/track/bicycle); nothing can "
                                           "path along this segment")

            check_asset(m, s["mesh"]["profile"], where, report)
            for lod in s["mesh"].get("lods", []):
                check_asset(m, lod, where, report)
            check_budget(m, {"assetCategory": s.get("assetCategory", "segment"),
                             "mesh": s["mesh"]["profile"], "lods": s["mesh"].get("lods", [])}, where, report)
            if "icon" in s:
                check_asset(m, s["icon"], where, report)
    return count, seg_count


def check_placeholders(reg: Registry, report: Report) -> None:
    if "Core.Placeholder.Building" not in reg.building_ids:
        report.error("Core", "Core.Placeholder.Building is missing; saves with missing modules cannot load")


def check_scripts(order: list[Module], report: Report) -> None:
    for m in order:
        for rel in m.manifest.get("logic", {}).get("scripts", []):
            if not m.source.exists(rel):
                report.error(f"{m.source.label}/manifest.json", f"script not found: {rel}")


def check_translations(order: list[Module], report: Report) -> None:
    for m in order:
        if not m.source.exists("localization/en.json"):
            continue
        en_keys = set((m.source.read_json("localization/en.json", Report()) or {}).get("Translations", {}))
        for rel in m.source.list_dir("localization"):
            if rel.endswith("/en.json") or not rel.endswith(".json"):
                continue
            data = m.source.read_json(rel, report)
            if data is None:
                continue
            keys = set(data.get("Translations", {}))
            where = f"{m.source.label}/{rel}"
            missing, extra = en_keys - keys, keys - en_keys
            if missing:
                report.note(where, f"{len(missing)} of {len(en_keys)} strings untranslated (English will be shown)")
            for k in sorted(extra):
                report.warn(where, f"key '{k}' does not exist in en.json.{did_you_mean(k, en_keys)}")


# --------------------------------------------------------------------------- #
def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("modules_dir", nargs="?", default=str(ROOT / "Modules"))
    ap.add_argument("--disable", action="append", default=[], metavar="MODULE",
                    help="pretend this module is not installed (repeatable)")
    ap.add_argument("--core-only", action="store_true",
                    help="load only Core: the game must still boot with zero modules")
    ap.add_argument("--strict", action="store_true", help="fail on warnings too")
    ap.add_argument("--quiet", action="store_true", help="hide notes")
    ap.add_argument("--skip-assets", action="store_true", help="don't check that meshes/icons exist")
    args = ap.parse_args()
    global CHECK_ASSETS
    CHECK_ASSETS = not args.skip_assets

    report = Report()
    mods = discover(Path(args.modules_dir), report)
    disabled = set(args.disable) | ({k for k in mods if k != "Core"} if args.core_only else set())
    order = resolve(mods, disabled, report)
    count = seg_count = 0
    if order:
        reg = Registry()
        core = mods["Core"].source
        if core.exists("asset_budgets.json"):
            BUDGETS.update(core.read_json("asset_budgets.json", report) or {})
        register(order, reg, report)
        count, seg_count = check_content(order, reg, report)
        check_placeholders(reg, report)
        check_scripts(order, report)
        check_translations(order, report)

    print("Load order: " + (" -> ".join(f"{m.id} {m.version}" for m in order) or "(nothing)"))
    off = [m.id for m in mods.values() if not m.enabled]
    if off:
        print("Not loaded: " + ", ".join(off))
    print(f"Buildings:  {count}")
    print(f"Segments:   {seg_count}\n")
    for line in report.errors + report.warnings + ([] if args.quiet else report.notes):
        print(line)

    failed = bool(report.errors) or (args.strict and bool(report.warnings))
    print(f"\n{len(report.errors)} error(s), {len(report.warnings)} warning(s), {len(report.notes)} note(s)"
          f" -> {'FAILED' if failed else 'OK'}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
