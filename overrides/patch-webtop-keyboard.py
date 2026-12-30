#!/usr/bin/env python3
"""Preserve physical Option keys as Linux Alt in the pinned Selkies client."""
import hashlib
import sys
from pathlib import Path

path = Path(sys.argv[1] if len(sys.argv) > 1 else "/usr/share/selkies/web/selkies-core.js")
original = path.read_bytes()
index = path.with_name("index.html")
html = index.read_text()
patches = (
    (
        b"case U.XK_Alt_L:i=U.XK_Mode_switch;break;",
        b"case U.XK_Alt_L:if(!W.isMacDesktop())i=U.XK_Mode_switch;break;",
    ),
    (
        b"case U.XK_Alt_R:i=U.XK_ISO_Level3_Shift",
        b"case U.XK_Alt_R:if(!W.isMacDesktop())i=U.XK_ISO_Level3_Shift",
    ),
    (
        b"let r=G.getKeyCode(t),i=G.getKeysym(t);",
        b"let r=G.getKeyCode(t),i=G.getKeysym(t);if(W.isMacDesktop()&&(this._keyDownList.AltLeft===U.XK_Alt_L||this._keyDownList.AltRight===U.XK_Alt_R)&&!ln[r]){let k=G.getKeysymFromCode(r);if(k!==null)i=k}",
    ),
)
# Idempotence for the same client, and fail on any unexpected upstream change.
if all(original.count(new) == 1 for _, new in patches) and html.count('src="selkies-core.js?v=webtop-alt-1"') == 1:
    print("Webtop Option patch already applied")
    raise SystemExit(0)
if hashlib.sha256(original).hexdigest() != "a7bf18700ba82771b2770012241a97626d6236bf6b5149869baea99142e060fa":
    raise SystemExit("Unexpected Selkies client version; review Option mapping before patching")
patched = original
for old, new in patches:
    if patched.count(old) != 1:
        raise SystemExit(f"Expected exactly one keyboard patch target: {old!r}")
    patched = patched.replace(old, new, 1)
# Bump only this module URL, so a browser refresh doesn't reuse the old JS.
if html.count('src="selkies-core.js"') != 1:
    raise SystemExit("Unexpected Selkies index; review cache-busting target")
path.write_bytes(patched)
index.write_text(html.replace('src="selkies-core.js"', 'src="selkies-core.js?v=webtop-alt-1"'))
print("Webtop both Option keys send Linux Alt")
