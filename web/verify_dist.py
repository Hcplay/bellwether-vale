"""Validate the static game, its engine, asset boundaries and local import graph."""
import gzip
import re
import struct
from pathlib import Path
from bundle import STATIC

root = Path("dist")
assert (root / "engine.wasm").read_bytes().startswith(b"\0asm\1\0\0\0")
data = gzip.decompress((root / "world.bin").read_bytes())
names = set()
offset = 0
while offset < len(data):
    n, size = struct.unpack_from("<HI", data, offset)
    offset += 6
    name = data[offset:offset + n].decode()
    assert name and name not in names and not name.startswith("/") and ".." not in name
    names.add(name)
    offset += n
    if name.endswith((".frag", ".vert")):
        assert data[offset:offset+size] == (Path("web/shaders") / name).read_bytes()
    offset += size
assert offset == len(data)
assert {"game_config.json", "psx_world.vert", "psx_blit.frag", "meshes/vale/river-rowboat.msh",
        "textures/vale_palette.tga", "audio/score_vale.mp3", "audio/score_citadel.mp3"} <= names
for name in (*STATIC, "engine.mjs", "LICENSE"):
    assert (root / name).stat().st_size
versions = set()
for name in ("index.html", "style.css", "game.mjs"):
    for target, revision in re.findall(r'\./([\w.-]+)\?v=(\w+)', (root / name).read_text()):
        assert (root / target).exists(), target
        versions.add(revision)
assert len(versions) == 1 and "vale4" not in versions
print(f"Validated the static game, WebAssembly header, and {len(names)} packed assets.")
