"""StarCraft II building -> build.py's arrays: an .m3 read from the installed game, posed as it stands.

build.py calls read_m3() for a prop with an `sc2` entry. The game files come from the local install through
Extensions/ASECM3/tools/sc2fetch, the posed mesh and materials from the ASECM3 inspectors (build/asec-m3).
Only what a 3.3.5a M2 can show is kept: diffuse with the team colour baked in, the decal (second UV set) and the
glow as overlays, and one looping animation (read_motion). Normal maps and the specular light are left behind.
"""
import json
import os
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image

REPO = Path(__file__).resolve().parents[2]
FETCH = Path(os.environ.get("SC2FETCH", "G:/housing-build/sc2/fetch-build/Release/sc2fetch.exe"))
INSPECT = REPO / "build/asec-m3/bin/Release"
ROOT = "mods\\{}.sc2mod\\base.sc2assets\\assets\\"
TEAM_BLUE = (0, 66, 255)  # StarCraft II's blue player


def fetch(install, files, out):
    """files: paths under assets\\. liberty's copy wins over core's."""
    manifest = out / "fetch.txt"
    manifest.write_text("".join(f"{ROOT.format(mod)}{f}\t{(out / f.rsplit(chr(92), 1)[-1]).as_posix()}\n"
                                for mod in ("core", "liberty") for f in files))
    subprocess.run([str(FETCH), f"local:{install}", "getmany", str(manifest)], capture_output=True)  # nonzero: one mod lacks it
    paths = [out / f.rsplit("\\", 1)[-1] for f in files]
    missing = [p.name for p in paths if not p.exists()]
    if missing:
        raise SystemExit(f"not in {install}: {missing}")
    return paths


def read_motion(spec, model, sequences, group, regions, glows):
    """The building's looping sequence, sampled: the mesh's own bones as whole matrices, so the M2 needs no hierarchy.
    regions: [region] per part, glows: the [material, layer] a part's light comes from, or None.
    -> dict(ms, times, skin [time][bone][16, column-major; read_m3 makes them 4x4], parts: bind positions, normals, weights and bones of each,
    glow: each part's brightness over time, or None)"""
    sequence = next(a for a in sequences if a["name"] == spec.get("sequence", "Stand"))
    ms = sequence["end"] - sequence["start"]
    step = 16 if ms < 2500 else 66 if ms < 10000 else 133  # short loops are machinery that snaps back
    times = np.unique(np.linspace(0, ms, max(2, round(ms / step) + 1)).astype(int))
    at = [min(int(t), ms - 1) + sequence["start"] for t in times]
    with ThreadPoolExecutor(8) as pool:
        poses = list(pool.map(lambda t: np.array(inspect("ASECM3PoseInspect.exe", model, group, t)["skin"]), at))
        lights = list(pool.map(lambda t: {v["path"]: v["value"][0] for v in
                                          inspect("ASECM3MaterialEvaluationInspect.exe", model, group, t)["values"]}, at))
    mesh = inspect("ASECM3Inspect.exe", model, "--geometry")
    parts = []
    for part in regions:
        P, N, weights, bones = [], [], [], []
        for r in (mesh["regions"][i] for i in part):
            v = mesh["vertexData"][r["firstVertex"]:r["firstVertex"] + r["vertices"]]
            w, palette = np.array([x["weights"] for x in v]), np.array(r["bones"])
            P += [x["position"] for x in v]
            N += [x["normal"] for x in v]
            weights.append(w)
            bones.append(palette[np.where(w > 0, [x["lookup"] for x in v], 0)])
        parts.append(dict(P=np.array(P), N=np.array(N), weights=np.concatenate(weights), bones=np.concatenate(bones)))
    return dict(ms=ms, times=times, skin=np.array(poses), parts=parts,
                glow=[None if g is None else np.array([l[f"m{g[0]}.l{g[1]}.color_multiply"] for l in lights]) for g in glows])


def inspect(tool, *args):
    data = json.loads(subprocess.run([str(INSPECT / tool), *map(str, args)], capture_output=True, text=True).stdout)
    data = data["files"][0] if "files" in data else data
    if not data["ok"]:
        raise SystemExit(f"{tool}: {data}")
    return data


def picture(image, channels):
    """A layer's image as the game samples it: channels 0 RGB, 1 RGBA, 2 alpha alone."""
    if channels == 2:
        return Image.merge("RGB", [image.getchannel("A")] * 3)
    return image if channels == 1 else image.convert("RGB")


def read_m3(spec, install, out):
    """-> parts, motion (read_motion). Parts: [(kind, positions, normals, triangles, UVs, image, wrap)], Blender axes (front -Y, Z up), the bodies first.
    Kinds: body, decal (blended over it), glow (added to it). wrap: the M2 texture flags (1 repeats u, 2 repeats v)."""
    out.mkdir(parents=True, exist_ok=True)
    model, = fetch(install, [spec["model"]], out)
    sequences = inspect("ASECM3Inspect.exe", model)["animations"]
    index = [a["name"] for a in sequences].index(spec.get("sequence", "Stand"))
    scene = inspect("ASECM3SceneInspect.exe", model, index, 0)
    materials = inspect("ASECM3MaterialInspect.exe", model)["materials"]
    team = np.array(spec.get("team", TEAM_BLUE)) / 255
    turn = spec.get("turn", 0)  # quarter turns that bring the side with the door to the front
    c, s = [(1, 0), (0, 1), (-1, 0), (0, -1)][turn]
    spin = np.array([[c, s, 0], [-s, c, 0], [0, 0, 1]], float)

    by_material = {}
    for batch in scene["batches"]:
        if batch["region"] in spec["regions"]:
            m = materials[batch["material"]]
            at = m["composite"][0]["materialReference"] if m["composite"] else batch["material"]  # a composite's first layer
            by_material.setdefault(at, []).append(batch["region"])
    bodies, overlays = [], []  # each with (its regions, its light's [material, layer])
    for at, regions in sorted(by_material.items(), key=lambda kv: min(kv[1])):
        P, N, UV, tris, count = [], [], [], [], 0
        for r in sorted((r for r in scene["regions"] if r["region"] in regions), key=lambda r: r["region"]):
            P += [v["p"] for v in r["vertices"]]
            N += [v["n"] for v in r["vertices"]]
            UV += [v["uv"] for v in r["vertices"]]
            tris.append(np.array(r["indices"]).reshape(-1, 3) + count)
            count = len(P)
        P, N, UV, tris = np.array(P) @ spin, np.array(N) @ spin, np.array(UV, np.float32), np.concatenate(tris)
        flat = np.cross(P[tris[:, 1]] - P[tris[:, 0]], P[tris[:, 2]] - P[tris[:, 0]])
        assert (np.einsum("ij,ij->i", flat, N[tris].sum(1)) > 0).mean() > 0.9, "triangles wound the other way"

        material = {p["name"]: p["value"] for p in materials[at]["record"]["properties"]}
        layers = {}
        for number, l in enumerate(materials[at]["layers"]):
            if l["image"]:
                v = {p["name"]: p["value"] for p in l["record"]["properties"]}
                if v["color_multiply.default"] > 0:  # 0: only an animation lights it
                    layers[l["role"]] = dict(file=l["image"].replace("/", "\\").split("\\", 1)[1].lower(), channels=v["color_channels"],
                                             uv=UV[:, 2:4] if v["uv_source"] == 1 else UV[:, :2], wrap=v["flags"] >> 2 & 3,
                                             second=v["uv_source"] == 1, number=number)
        wanted = {k: layers[k] for k in ("layer_diff", "layer_decal", "layer_emis1", "layer_emis2") if k in layers}
        for l, path in zip(wanted.values(), fetch(install, [l["file"] for l in wanted.values()], out)):
            l["image"] = picture(Image.open(path).convert("RGBA"), l["channels"])
        # the faces a second UV set spreads over a decal; the rest sit on one texel of it
        spread = lambda uv: tris[np.ptp(uv[tris], axis=1).max(1) > 0.02]

        body = wanted["layer_diff"]
        rgba = np.asarray(body["image"].convert("RGBA"), np.float64) / 255
        # the diffuse's alpha says how much of it shows over the team colour; `gain` stands in for the game's brighter light
        rgb = rgba[..., :3] * rgba[..., 3:] + team * (1 - rgba[..., 3:])
        rgb = 1 - (1 - np.clip(rgb, 0, 1)) ** spec.get("gain", 1.0)  # lifts the darks, never clips
        regions = sorted(regions)
        bodies.append((("body", P, N, tris, body["uv"], Image.fromarray((rgb * 255).round().astype(np.uint8)), body["wrap"]),
                       regions, None))
        if "layer_decal" in wanted:
            l = wanted["layer_decal"]
            overlays.append((("decal", P, N, spread(l["uv"]), l["uv"], l["image"].convert("RGBA"), l["wrap"]), regions, None))
        for role, blend in (("layer_emis1", "blend_mode_emis1"), ("layer_emis2", "blend_mode_emis2")):
            if role in wanted:
                l = wanted[role]
                glow = l["image"].convert("RGB")
                if material[blend] == 4:  # added in the team colour
                    glow = Image.fromarray((np.asarray(glow) * team).round().astype(np.uint8))
                if max(high for _, high in glow.getextrema()) > 8:
                    overlays.append((("glow", P, N, spread(l["uv"]) if l["second"] else tris, l["uv"], glow, l["wrap"]),
                                     regions, (at, l["number"])))
    parts, regions, glows = zip(*bodies, *(o for o in overlays if len(o[0][3])))  # a mesh may leave its decal unused
    motion = read_motion(spec, model, sequences, scene["sequenceGroups"][index], regions, glows)
    for part in motion["parts"]:
        part["P"], part["N"] = part["P"] @ spin, part["N"] @ spin
    turned = np.eye(4)
    turned[:3, :3] = spin.T
    motion["skin"] = turned @ motion["skin"].reshape(len(motion["times"]), -1, 4, 4).swapaxes(2, 3) @ turned.T
    return list(parts), motion
