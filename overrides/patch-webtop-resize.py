#!/usr/bin/env python3
"""Coalesce fullscreen viewport changes before resizing the Selkies stream."""
import hashlib
import sys
from pathlib import Path

path = Path(sys.argv[1] if len(sys.argv) > 1 else "/usr/share/selkies/web/selkies-core.js")
index = path.with_name("index.html")
original = path.read_bytes()
html = index.read_text()
old = b"Xt=kc(()=>{W(),i()},500)"
new = b"Xt=kc(()=>{W(),i()},1000)"
old_url = 'src="selkies-core.js?v=webtop-alt-1"'
new_url = 'src="selkies-core.js?v=webtop-alt-resize-1"'
if original.count(new) == 1 and html.count(new_url) == 1:
    print("Webtop resize patch already applied")
    raise SystemExit(0)
# This is the pinned client AFTER applying the Option keyboard patch.
if hashlib.sha256(original).hexdigest() != "2bc6cd461e570b0fc2d65692050959e2a6deedb80e29f35f482e195538beaa08":
    raise SystemExit("Unexpected Selkies client version; review resize handler before patching")
if original.count(old) != 1 or html.count(old_url) != 1:
    raise SystemExit("Unexpected resize or cache-busting target")
path.write_bytes(original.replace(old, new, 1))
index.write_text(html.replace(old_url, new_url, 1))
print("Webtop waits for the browser viewport to settle before resizing")
