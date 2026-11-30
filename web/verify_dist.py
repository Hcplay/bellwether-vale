"""Check that the deploy folder has a usable WebAssembly module and the expected world assets."""
from base64 import b64decode
import gzip
import json
from pathlib import Path
import struct

root = Path("dist")


def parts(name):
    names = json.loads((root / (name + ".json")).read_text())
    return b"".join(b64decode((root / path).read_bytes(), validate=True) for path in names)


assert parts("engine.wasm").startswith(b"\0asm\1\0\0\0")
data = gzip.decompress(parts("assets.gz"))
names = set()
offset = 0
while offset < len(data):
    name_length, file_length = struct.unpack_from("<HI", data, offset)
    offset += 6
    names.add(data[offset:offset + name_length].decode())
    offset += name_length + file_length
assert offset == len(data)
assert {"game_config.json", "psx_world.vert", "psx_blit.frag", "meshes/vale/river-rowboat.msh",
        "textures/vale_palette.tga", "audio/score_vale.mp3", "audio/score_citadel.mp3"} <= names
for path in ("index.html", "engine.mjs", "style.css", "game.mjs", "sound.mjs", "text.mjs", "LICENSE", "robots.txt", "CREDITS.txt"):
    assert (root / path).is_file()
print(f"Validated the static game, WebAssembly header, and {len(names)} packed assets.")
