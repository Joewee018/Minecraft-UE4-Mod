"""Install a private Minecraft 1.20.1 texture overlay into a stopped CRB client."""
from pathlib import Path
from PIL import Image
import io
import json
import sys
import zipfile

ROOT = "assets/minecraft/textures/"
NAME = "CRB-Optimum-64x.zip"

def read_tile(src, path):
    # This pack's root grass tile is an installation notice. Its connected
    # texture rule is a four-by-four repeat in row-major order.
    if path in (ROOT+"block/grass_block_top"+suffix for suffix in (".png","_n.png","_s.png")):
        suffix = path[len(ROOT+"block/grass_block_top"):]
        tile = Image.new("RGBA",(256,256))
        for i in range(16):
            name = f"assets/minecraft/optifine/ctm/grass_block_top/{i+1}{suffix}"
            with Image.open(io.BytesIO(src.read(name))) as piece:
                if piece.size != (64,64):
                    raise ValueError(f"Unexpected repeat tile {name}")
                tile.paste(piece,(i%4*64,i//4*64))
        stream = io.BytesIO()
        tile.save(stream, "PNG")
        return stream.getvalue()
    if path.endswith("fire_0.png.mcmeta") or path.endswith("fire_1.png.mcmeta"):
        # The bundled strips have fewer frames than the metadata refers to.
        meta=json.loads(src.read(path))
        meta["animation"].pop("frames",None)
        return json.dumps(meta).encode()
    return src.read(path)

def texture(path):
    if not path.startswith(ROOT) or ".." in path or "\\" in path:
        return None
    name = path[len(ROOT):]
    if not name.endswith((".png", ".png.mcmeta")):
        return None
    if name.removesuffix(".mcmeta").endswith(("_n.png", "_s.png")):
        return None
    if name.startswith(("block/water_", "misc/underwater", "colormap/water")):
        return None
    # Mojang changed the equipment directory after 1.20.1.
    for slot, layer in (("humanoid", 1), ("humanoid_leggings", 2)):
        prefix = "entity/equipment/" + slot + "/"
        if name.startswith(prefix):
            item, ext = name[len(prefix):].split(".", 1)
            suffix = "_overlay" if item.endswith("_overlay") else ""
            item = item.removesuffix("_overlay").replace("golden", "gold")
            return ROOT + f"models/armor/{item}_layer_{layer}{suffix}.{ext}"
    return ROOT + name

def install(source, client):
    packs = client / "resourcepacks"
    packs.mkdir(parents=True, exist_ok=True)
    target = packs / NAME
    draft = target.with_suffix(".tmp")
    with zipfile.ZipFile(source) as src, zipfile.ZipFile(draft, "w", zipfile.ZIP_DEFLATED) as dst:
        dst.writestr("pack.mcmeta", json.dumps({"pack": {"pack_format": 15, "description": "Optimum Realism 64x | CRB water"}}))
        for name in src.namelist():
            if name!=name.lower() or " " in name:
                continue
            if name.startswith(ROOT+"block/") and name.endswith("_n.png") and "block/water_" not in name:
                base = name[:-6]
                if base+".png" not in src.NameToInfo:
                    continue
                normal = Image.open(io.BytesIO(read_tile(src,name))).convert("RGB")
                spec_name = base+"_s.png"
                spec = (Image.open(io.BytesIO(read_tile(src,spec_name))).convert("RGB").resize(normal.size)
                        if spec_name in src.NameToInfo else Image.new("RGB", normal.size, (32, 0, 0)))
                x, y, _ = normal.split()
                smooth, reflect, _ = spec.split()
                # Preserve RGB for nonmetals even in loaders that clear zero-alpha texels.
                metal = reflect.point(lambda v: 255 if v >= 230 else 1)
                encoded = io.BytesIO()
                Image.merge("RGBA", (x,y,smooth,metal)).save(encoded, "PNG")
                dst.writestr("assets/crb/finish/"+base[len(ROOT):]+".png", encoded.getvalue())
            dest = name if name in ("credits.txt", "pack.png") else texture(name)
            if dest and dest not in dst.NameToInfo:
                dst.writestr(dest, read_tile(src,name))
    with zipfile.ZipFile(draft) as pack:
        assert pack.testzip() is None and ROOT+"block/grass_block_top.png" in pack.namelist()
        assert not any("block/water_" in n for n in pack.namelist())
        print(len(pack.namelist()), "entries", target)
    draft.replace(target)
    opts = client / "options.txt"
    lines = opts.read_text(encoding="utf-8-sig").splitlines() if opts.exists() else []
    idx = next((i for i, line in enumerate(lines) if line.startswith("resourcePacks:")), len(lines))
    selected = json.loads(lines[idx].split(":", 1)[1]) if idx < len(lines) else []
    if "file/" + NAME not in selected:
        selected.append("file/" + NAME)
        lines[idx:idx+1] = ["resourcePacks:" + json.dumps(selected, separators=(",", ":"))]
        opts.write_text("\n".join(lines)+"\n", encoding="utf-8")

if __name__ == "__main__":
    install(Path(sys.argv[1]), Path(sys.argv[2]) if len(sys.argv)>2 else Path(__file__).resolve().parents[1]/"Work/mc")
