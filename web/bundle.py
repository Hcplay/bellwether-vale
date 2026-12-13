"""Build a two-download game payload and an optional file:// edition, without Node dependencies."""
from base64 import b64decode, b64encode
from hashlib import sha256
from pathlib import Path
import gzip
import json
import re
import shutil
import struct
import sys

WEB = Path(__file__).resolve().parent
DIST = WEB.parent / "dist"
STATIC = ("index.html", "style.css", "game.mjs", "sound.mjs", "text.mjs", "atlas.mjs",
          "vale.webp", "cinzel.woff2", "Cinzel-OFL.txt", "robots.txt", "CREDITS.txt")


def assets():
    folder = WEB / "payload"
    parts = json.loads((folder / "assets.gz.json").read_text())
    packed = gzip.decompress(b"".join(b64decode((folder / name).read_bytes(), validate=True)
                                      for name in parts))
    offset = 0
    result = bytearray()
    while offset < len(packed):
        n, size = struct.unpack_from("<HI", packed, offset)
        offset += 6
        name = packed[offset:offset+n]
        offset += n
        data = packed[offset:offset+size]
        offset += size
        # Keep GLSL reviewable and rebuildable without the original Android assets.
        if name.endswith((b".vert", b".frag")):
            data = (WEB / "shaders" / name.decode()).read_bytes()
        result.extend(struct.pack("<HI", n, len(data)))
        result.extend(name)
        result.extend(data)
    assert offset == len(packed)
    return gzip.compress(result, compresslevel=7, mtime=0)


def copy_static():
    shutil.copyfile(WEB.parent / "LICENSE", DIST / "LICENSE")
    for name in STATIC:
        shutil.copyfile(WEB / name, DIST / name)
    (DIST / "world.bin").write_bytes(assets())
    # Every import and binary fetch in a build shares a cache key.
    digest = sha256()
    for name in (*STATIC, "engine.mjs", "engine.wasm", "world.bin"):
        digest.update((DIST / name).read_bytes())
    revision = digest.hexdigest()[:12]
    for name in ("index.html", "style.css", "game.mjs"):
        path = DIST / name
        path.write_text(path.read_text().replace("?v=vale4", "?v=" + revision))
    for pattern in ("engine.wasm.*.b64", "assets.gz.*.b64", "engine.wasm.json", "assets.gz.json"):
        for old in DIST.glob(pattern):
            old.unlink()


def offline(output):
    def encoded(name):
        return b64encode((DIST / name).read_bytes()).decode()
    def read(name):
        return (DIST / name).read_text()
    html = read("index.html")
    css = read("style.css")
    for name, mime in (("cinzel.woff2", "font/woff2"), ("vale.webp", "image/webp")):
        css = re.sub(re.escape("./" + name) + r"(?:\?v=\w+)?", "data:" + mime + ";base64," + encoded(name), css)
    html = re.sub(r'<link rel="stylesheet".*?>', lambda _: "<style>" + css + "</style>", html)
    html = re.sub(r'<link rel="(?:preload|modulepreload|license)".*?>', "", html)
    for name in ("CREDITS.txt", "LICENSE", "Cinzel-OFL.txt"):
        html = html.replace(f'href="./{name}"', f'download="{name}" href="data:text/plain;base64,{encoded(name)}"')
    inline = {name: encoded(name) for name in ("engine.mjs", "engine.wasm", "world.bin")}
    js = "const localBuild=" + json.dumps(inline) + ";\n"
    for name in ("text.mjs", "sound.mjs", "atlas.mjs", "game.mjs"):
        js += re.sub(r"^import .*?;$", "", read(name), flags=re.MULTILINE).replace("export ", "") + "\n"
    html = re.sub(r'<script type="module" src=".*?"></script>',
                  lambda _: '<script type="module">' + js.replace("</script", r"<\/script") + "</script>", html)
    Path(output).write_text(html)


if __name__ == "__main__":
    copy_static()
    if len(sys.argv) > 1:
        offline(sys.argv[1])
