"""Create a private build input without touching the tracked catalog."""
import json
import re
from urllib.parse import urlsplit


def configure(root, filename):
    sources = json.loads(filename.read_text())
    if not isinstance(sources, dict):
        raise ValueError("Expected a mapping of title IDs to URL and size")
    rows = (root / "generated/catalog.h").read_text().splitlines()
    unused = set(sources)
    for i, row in enumerate(rows):
        match = re.match(r'    \{"(CUSA[0-9]{5})",', row)
        if not match or match[1] not in unused:
            continue
        key = match[1]
        spec = sources[key]
        url, size = spec["url"], spec["size"]
        parts = urlsplit(url)
        if (not url.startswith("https://") or not parts.hostname or parts.username is not None
                or parts.fragment or len(url) > 1900 or not url.isascii()
                or re.search(r'[\x00-\x20\x7f"\\]', url)
                or type(size) is not int or not 96 <= size <= 1024**4):
            raise ValueError(f"Invalid source for {key}")
        literal = json.dumps(url).replace('?', r'\?')
        rows[i], n = re.subn(r', "", [0-9]+ULL,', lambda _: f', {literal}, {size}ULL,', row)
        if n != 1:
            raise ValueError(f"Unexpected catalog format for {key}")
        unused.remove(key)
    if unused:
        raise ValueError("Unknown catalog title ID")
    (root / "build/catalog-local.h").write_text("\n".join(rows) + "\n")
