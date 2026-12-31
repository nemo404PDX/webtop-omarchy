#!/usr/bin/env python3
"""Apply only to the pinned Selkies 2.3.0 workspace revision.
Invoke with the checkout root; does not build or install Selkies.
"""
import hashlib,sys
from pathlib import Path
if len(sys.argv)!=2: raise SystemExit('usage: apply.py SELKIES_CHECKOUT')
root=Path(sys.argv[1]); host=root/'crates/pixelflux/src/wayland/host.rs'
raw=host.read_bytes()
if hashlib.sha256(raw).hexdigest() != "48bced0720166825c6713ec9fe5b4452027887c03d6e65909b497283d2b5f3a2":
    raise SystemExit("expected Selkies 2.3.0 pinned host.rs SHA-256")
s=raw.decode()
# Separate the ext loop from the wlr fallback; leave DMA-BUF and wlr behavior unchanged.
start=s.index('fn capture_loop_ext(');end=s.index('/// Open an ext capture session on',start)
head,loop,tail=s[:start],s[start:end],s[end:]
def patch(old,new):
    global loop
    if loop.count(old)!=1: raise SystemExit(f'unexpected pinned source: {old[:80]!r}')
    loop=loop.replace(old,new,1)
patch('    let mut consecutive_failures = 0u32;', '''    let mut consecutive_failures = 0u32;
    // Opt-in proof path: only CPU SHM slots in this ext-image-copy session.
    let track_shm_damage = std::env::var("PIXELFLUX_HOST_SHM_DAMAGE").is_ok_and(|v| !v.is_empty() && v != "0");
    let mut slot_damage = SlotDamage::new(SLOTS);''')
patch('''            for s in slots.iter_mut() {
                *s = None;
            }''','''            for s in slots.iter_mut() {
                *s = None;
            }
            slot_damage.invalidate();''')
patch('''            session_paints = want_paint;
            continue;''','''            session_paints = want_paint;
            slot_damage.invalidate();
            continue;''')
patch('''        state.reset_frame();
        let frame = {''','''        state.reset_frame();
        let use_slot_damage = track_shm_damage && matches!(slots[slot_idx].as_ref(), Some(SlotBuffer::Cpu { .. }));
        let frame = {''')
patch('''            // Slots rotate, so the attached buffer holds a frame from SLOTS captures
            // ago: everything in it is stale from the host's point of view.
            frame.damage_buffer(0, 0, cw, ch);''','''            // A slot can be older than the session's last captured frame. Carry the
            // intervening compositor reports for this particular SHM buffer.
            if use_slot_damage {
                for DamageRect(x, y, w, h) in slot_damage.request(slot_idx, cw, ch) {
                    frame.damage_buffer(x, y, w, h);
                }
            } else {
                frame.damage_buffer(0, 0, cw, ch);
            }''')
patch('''        if aborted || state.ext_serial != seen_serial {
            free.push(slot_idx);''','''        if aborted || state.ext_serial != seen_serial {
            // A cancelled frame may have completed on the host but been discarded
            // here; its damage report can no longer be trusted as contiguous.
            slot_damage.invalidate();
            free.push(slot_idx);''')
patch('''        if state.failed {
            free.push(slot_idx);''','''        if state.failed {
            slot_damage.invalidate();
            free.push(slot_idx);''')
patch('''        let damage = std::mem::take(&mut state.damage);''','''        let damage = std::mem::take(&mut state.damage);
        if use_slot_damage {
            let rects: Vec<_> = damage.iter().map(|r| DamageRect(r.loc.x, r.loc.y, r.size.w, r.size.h)).collect();
            slot_damage.record(slot_idx, &rects, cw, ch);
        } else {
            slot_damage.invalidate();
        }''')
# Nested module path is relative to host.rs; store helper adjacent to host.rs.
module='#[path = "slot_damage.rs"]\nmod slot_damage;\nuse self::slot_damage::{DamageRect, SlotDamage};\n\n'
if 'mod slot_damage;' in s: raise SystemExit('already patched')
# Insert immediately before ExtOutcome, at module scope.
anchor='/// How the ext capture loop ended:'
if head.count(anchor)!=1: raise SystemExit('unexpected module anchor')
head=head.replace(anchor,module+anchor,1)
helper=Path(__file__).with_name('slot_damage.rs')
(host.parent/'slot_damage.rs').write_bytes(helper.read_bytes())
host.write_text(head+loop+tail)
