"""Package Bellwether's original world and browser-encoded audio."""
import base64
import gzip
import json
from pathlib import Path
import struct
import subprocess
import sys

CHUNK_SIZE = 73728


def encode(path):
    raw = path.read_bytes()
    parts = []
    for i, start in enumerate(range(0, len(raw), CHUNK_SIZE)):
        part = f"{path.name}.{i:02}.b64"
        path.with_name(part).write_bytes(base64.b64encode(raw[start:start + CHUNK_SIZE]))
        parts.append(part)
    path.with_suffix(path.suffix + ".json").write_text(json.dumps(parts) + "\n")
    path.unlink()


def pack_assets(output):
    packed = bytearray()
    root = Path("assets")
    files = sorted(path for folder in ("meshes", "textures", "audio")
                   for path in (root / folder).rglob("*")
                   if path.is_file() and path.name != "reference_audio.mp3")
    files += sorted(root.glob("*.txt"))
    files += sorted(path for directory in ("configs", "shaders") for path in Path(directory).iterdir()
                    if path.is_file())
    for path in files:
        name = path.relative_to(root).as_posix() if path.is_relative_to(root) else path.name
        if path.suffix == ".pcm":
            stereo = path.name.startswith("score_")
            content = subprocess.check_output(["ffmpeg", "-v", "error", "-f", "s16le", "-ar", "22050",
                "-ac", "2" if stereo else "1", "-i", str(path), "-c:a", "libmp3lame",
                "-b:a", "96k" if stereo else "40k", "-f", "mp3", "-"])
            name = name.removesuffix(".pcm") + ".mp3"
        else:
            content = path.read_bytes()
        title = name.encode()
        packed.extend(struct.pack("<HI", len(title), len(content)))
        packed.extend(title)
        packed.extend(content)
    archive = output / "assets.gz"
    archive.write_bytes(gzip.compress(packed, compresslevel=9, mtime=0))
    encode(archive)


if __name__ == "__main__":
    if sys.argv[1] == "assets":
        pack_assets(Path(sys.argv[2]))
    else:
        encode(Path(sys.argv[2]))
