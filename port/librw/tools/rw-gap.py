#!/usr/bin/env python3
"""What of src/Game's RenderWare API the fakerw shim does not yet provide.

usage: rw-gap.py [--game DIR] [--fakerw DIR] [--out FILE] [--errors LOG] [--check]
"""
import argparse
import collections
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))

IDENT = re.compile(r"\b(R[wtp][A-Za-z0-9_]*)\b")
SOURCE = re.compile(r"\.(c|cpp|h)$")
ERROR = re.compile(r"^(.*?):(\d+):\d+: (?:fatal )?error: (.*)$")
BLOCK_COMMENT = re.compile(r"/\*.*?\*/", re.S)
LINE_COMMENT = re.compile(r"//[^\n]*")
STRING = re.compile(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'')
INCLUDE = re.compile(r"^\s*#\s*include.*$", re.M)

CATEGORIES = [
    ("d3d9", ("RwD3D9", "RxD3D9", "RpD3D9", "RwD3D8", "RxD3D8")),
    ("streams", ("RwStream", "rwSTREAM", "rwID_")),
    ("textures", ("RwTexture", "RwTexDictionary", "rwTEX", "rwID_TEX", "rwSTANDARDNATIVETEXTURE")),
    ("rasters/images", ("RwRaster", "RwImage", "RwRect", "rwRASTER", "rwIMAGE", "RwBitmap", "RwBitmapFormat")),
    ("cameras", ("RwCamera", "rwCAMERA")),
    ("frames/matrices", ("RwFrame", "RwMatrix", "rwMATRIX", "RwOpCombine", "rwFRAME")),
    ("maths", ("RwV2d", "RwV3d", "RwQuat", "RwSphere", "RwBBox", "RwPlane", "RwLine", "RwFrustum")),
    ("geometry/atomic/clump", ("RpGeometry", "RpAtomic", "RpClump", "RpMorph", "rpGEOMETRY", "rpATOMIC", "rpCLUMP")),
    ("materials/lights/world", ("RpMaterial", "RpLight", "RpWorld", "RpMesh", "RpTriangle", "RpSurface")),
    ("im2d/im3d", ("RwIm2D", "RwIm3D", "rwIM2D", "rwIM3D", "RwImVertex")),
    ("skin/animation", ("RpSkin", "RwMatrixWeights", "RpHAnim", "RtAnim", "RtQuat", "RpHAnimBlend")),
    ("matfx/uv/anisot", ("RpMatFX", "RpUVAnim", "RpAnisot", "RpMTEffect")),
    ("plugins", ("RwPlugin", "RwFrameRegister", "RwTexDictionaryRegister", "RwTextureRegister", "RpAtomicRegister",
                 "RpClumpRegister", "RpGeometryRegister", "RpWorldRegister", "RpMaterialRegister", "RpLightRegister",
                 "RwRasterRegister", "RwCameraRegister", "rwPlugin")),
    ("engine/memory", ("RwEngine", "RwMemory", "RwMalloc", "RwFree", "RwCalloc", "rwENGINE", "RwSubSystem",
                       "RwVideoMode", "rwVIDEOMODE")),
    ("errors/debug", ("RwError", "rwDEBUG", "rwerror", "rwERROR")),
]


def category(name):
    for title, prefixes in CATEGORIES:
        if name.startswith(prefixes):
            return title
    return "other"


def allowlist():
    path = os.path.join(HERE, "game-internal.txt")
    try:
        lines = open(path).read().splitlines()
    except FileNotFoundError:
        return []
    return [line.strip() for line in lines if line.strip() and not line.startswith("#")]


def code_of(text):
    text = BLOCK_COMMENT.sub("", text)
    text = LINE_COMMENT.sub("", text)
    text = STRING.sub('""', text)
    return INCLUDE.sub("", text)


def platform_units(path):
    if not path:
        return set()
    try:
        lines = open(path).read().splitlines()
    except FileNotFoundError:
        return set()
    return {line.strip() for line in lines if line.strip().startswith("src/")}


def scan(game, skip=set()):
    uses = collections.Counter()
    first = {}
    files = collections.defaultdict(set)
    for folder, _, names in os.walk(game):
        for name in names:
            if not SOURCE.search(name):
                continue
            path = os.path.join(folder, name)
            if os.path.relpath(path, ROOT) in skip:
                continue
            with open(path, errors="replace") as f:
                text = code_of(f.read())
            for lineno, line in enumerate(text.splitlines(), 1):
                for ident in IDENT.findall(line):
                    uses[ident] += 1
                    files[ident].add(os.path.relpath(path, ROOT))
                    first.setdefault(ident, (os.path.relpath(path, ROOT), lineno))
    return uses, files, first


def covered(fakerw):
    names = set()
    for folder, _, files in os.walk(fakerw):
        for name in files:
            if not SOURCE.search(name):
                continue
            with open(os.path.join(folder, name), errors="replace") as f:
                names.update(IDENT.findall(f.read()))
    return names


def game_internal(names, patterns):
    matched = set()
    for ident in names:
        for pattern in patterns:
            if ident.startswith(pattern):
                matched.add(ident)
                break
    return matched


def errors(log):
    groups = collections.defaultdict(list)
    with open(log, errors="replace") as f:
        for line in f:
            m = ERROR.match(line.strip())
            if not m:
                continue
            where, message = m.group(1), m.group(3)
            try:
                where = os.path.relpath(os.path.abspath(where), ROOT)
            except ValueError:
                pass
            groups[message].append(f"{where}:{m.group(2)}")
    return groups


def report(uses, files, first, shim, internal, log):
    missing = set(uses) - shim - internal
    by_category = collections.defaultdict(list)
    for ident in missing:
        by_category[category(ident)].append(ident)
    out = []
    out.append("# RenderWare API gap\n")
    out.append(f"- identifiers used by src/Game: {len(uses)}")
    out.append(f"- provided by fakerw: {len(set(uses) & shim)}")
    out.append(f"- game's own RenderWare-style names (game-internal.txt): {len(set(uses) & internal)}")
    out.append(f"- still missing from fakerw: {len(missing)}")
    out.append("")
    out.append("| subsystem | missing |")
    out.append("| --- | --- |")
    for title in [t for t, _ in CATEGORIES] + ["other"]:
        if by_category[title]:
            out.append(f"| {title} | {len(by_category[title])} |")
    out.append("")
    for title in [t for t, _ in CATEGORIES] + ["other"]:
        names = sorted(by_category[title])
        if not names:
            continue
        out.append(f"## {title}\n")
        out.append("| identifier | uses | first |")
        out.append("| --- | --- | --- |")
        for ident in names:
            path, lineno = first[ident]
            out.append(f"| `{ident}` | {uses[ident]} | {path}:{lineno} |")
        out.append("")
    if log:
        groups = errors(log)
        out.append(f"## Compiler diagnostics ({sum(len(v) for v in groups.values())} errors, "
                   f"{len(groups)} distinct)\n")
        out.append("| errors | message | example |")
        out.append("| --- | --- | --- |")
        for message, where in sorted(groups.items(), key=lambda kv: -len(kv[1])):
            out.append(f"| {len(where)} | {message.replace('|', '\\|')} | {where[0]} |")
        out.append("")
    return "\n".join(out) + "\n", missing


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--game", default=os.path.join(ROOT, "src", "Game"))
    parser.add_argument("--fakerw", default=os.path.join(ROOT, "port", "librw", "fakerw"))
    parser.add_argument("--out", default=os.path.join(ROOT, "build", "librw", "rw-gap.md"))
    parser.add_argument("--platform-units", default=os.path.join(ROOT, "port", "linux", "platform-units.cmake"),
                        help="the units not built by the target")
    parser.add_argument("--errors", help="a compiler log to add as the field/type gaps")
    parser.add_argument("--check", action="store_true", help="exit non-zero while a real gap remains")
    args = parser.parse_args()

    uses, files, first = scan(args.game, platform_units(args.platform_units))
    shim = covered(args.fakerw)
    internal = game_internal(set(uses), allowlist())
    text, missing = report(uses, files, first, shim, internal, args.errors)

    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    with open(args.out, "w") as f:
        f.write(text)
    print(f"{args.out}: {len(uses)} identifiers, {len(missing)} missing from fakerw")
    real = [ident for ident in missing if category(ident) != "d3d9"]
    if args.check and real:
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
