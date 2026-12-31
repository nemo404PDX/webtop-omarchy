// SPDX-License-Identifier: MPL-2.0
// Per-buffer history for ext-image-copy-capture-v1. Damage received from the
// compositor is relative to its last successful capture, not a buffer slot.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(crate) struct DamageRect(pub i32, pub i32, pub i32, pub i32);

// None = unknown contents; Some(empty) = this slot has the latest contents.
// Limit rectangle growth, conservatively reverting to full damage on overflow.
pub(crate) struct SlotDamage {
    pending: Vec<Option<Vec<DamageRect>>>,
}
impl SlotDamage {
    pub(crate) fn new(slots: usize) -> Self {
        Self { pending: vec![None; slots] }
    }
    pub(crate) fn invalidate(&mut self) {
        self.pending.fill(None);
    }
    pub(crate) fn request(&self, slot: usize, width: i32, height: i32) -> Vec<DamageRect> {
        self.pending[slot].clone().unwrap_or_else(|| vec![DamageRect(0, 0, width, height)])
    }
    pub(crate) fn record(&mut self, captured: usize, frame: &[DamageRect], width: i32, height: i32) {
        // A bad/absent damage report is not evidence that other slots are current.
        let valid = !frame.is_empty() && frame.iter().all(|&DamageRect(x,y,w,h)| {
            x >= 0 && y >= 0 && w > 0 && h > 0 &&
            x.checked_add(w).is_some_and(|end| end <= width) &&
            y.checked_add(h).is_some_and(|end| end <= height)
        });
        for (idx, slot) in self.pending.iter_mut().enumerate() {
            if idx == captured {
                *slot = Some(Vec::new());
            } else if let Some(rects) = slot {
                if !valid || rects.len().saturating_add(frame.len()) > 32 {
                    *slot = None;
                } else {
                    for &r in frame {
                        if !rects.contains(&r) { rects.push(r); }
                    }
                }
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    const FULL: DamageRect=DamageRect(0,0,1920,1080);
    const A:DamageRect=DamageRect(40,72,140,90);
    const B:DamageRect=DamageRect(1740,72,140,90);
    #[test] fn rotates_disjoint_updates() {
        let mut s=SlotDamage::new(3);
        assert_eq!(s.request(0,1920,1080),vec![FULL]);
        s.record(0,&[FULL],1920,1080);
        assert_eq!(s.request(1,1920,1080),vec![FULL]);
        s.record(1,&[A],1920,1080);
        assert_eq!(s.request(0,1920,1080),vec![A]);
        s.record(0,&[B],1920,1080);
        assert_eq!(s.request(1,1920,1080),vec![B]);
        assert_eq!(s.request(2,1920,1080),vec![FULL]);
        s.record(2,&[A],1920,1080);
        assert_eq!(s.request(1,1920,1080),vec![B,A]);
        assert!(s.request(2,1920,1080).is_empty());
    }
    #[test] fn repeated_slot_and_dropped_frame() {
        let mut s=SlotDamage::new(2);s.record(0,&[FULL],1920,1080);
        s.record(1,&[A],1920,1080);s.record(1,&[B],1920,1080);
        assert_eq!(s.request(0,1920,1080),vec![A,B]);
        assert!(s.request(1,1920,1080).is_empty());
        s.invalidate();assert_eq!(s.request(0,1920,1080),vec![FULL]);
        assert_eq!(s.request(1,1280,720),vec![DamageRect(0,0,1280,720)]);
    }
    #[test] fn invalid_report_or_unbounded_history_is_full() {
        let mut s=SlotDamage::new(2);s.record(0,&[FULL],1920,1080);s.record(1,&[DamageRect(i32::MAX,0,10,10)],1920,1080);
        assert_eq!(s.request(0,1920,1080),vec![FULL]);
        s.record(0,&[A],1920,1080);s.record(1,&[],1920,1080);
        assert_eq!(s.request(0,1920,1080),vec![FULL]);
        s.record(0,&[A],1920,1080);
        for x in 0..33 {s.record(1,&[DamageRect(x,0,1,1)],1920,1080);}
        assert_eq!(s.request(0,1920,1080),vec![FULL]);
    }
}
