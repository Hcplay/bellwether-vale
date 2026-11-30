"""Pack native assets for the browser and encode release files for GitHub transport."""
import base64
import gzip
import json
from pathlib import Path
import struct
import sys

output = Path(sys.argv[1])
packed = bytearray()
sources = [(Path("assets"), "meshes"), (Path("assets"), "textures"), (Path("assets"), "audio")]
files = [(path, path.relative_to(root).as_posix()) for root, folder in sources
         for path in sorted((root / folder).rglob("*"))
         if path.is_file() and path.name != "reference_audio.mp3"]
files += [(path, path.name) for root in ("configs", "shaders")
          for path in sorted(Path(root).glob("*")) if path.is_file()]
files += [(path, path.name) for path in Path("assets").glob("*.txt")]
for path, name in files:
    title, content = name.encode(), path.read_bytes()
    packed.extend(struct.pack("<HI", len(title), len(content)))
    packed.extend(title)
    packed.extend(content)
(output / "assets.gz").write_bytes(gzip.compress(packed, compresslevel=9, mtime=0))

# Static hosts can serve this encoding as ordinary text without custom MIME or headers.
for name in ("assets.gz", "engine.wasm"):
    raw = (output / name).read_bytes()
    parts = []
    for i, start in enumerate(range(0, len(raw), 147456)):
        part = f"{name}.{i:02}.b64"
        (output / part).write_bytes(base64.b64encode(raw[start:start + 147456]))
        parts.append(part)
    (output / (name + ".json")).write_text(json.dumps(parts) + "\n")
    (output / name).unlink()
