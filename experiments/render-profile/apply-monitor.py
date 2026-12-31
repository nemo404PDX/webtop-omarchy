#!/usr/bin/env python3
# The patched renderer uses SHM buffers, but upstream monitor commits only
# recognized DMA-BUFs and unconditionally picked a different SHM slot.
from pathlib import Path
p=Path('/tmp/hyprland/src/output/Monitor.cpp');s=p.read_text();old='''        if (const auto params = STATE.buffer->dmabuf(); params.success && params.format == m_owner->m_drmFormat)
            return;
''';new=old+'''        // A rendered CPU output buffer is just as valid as a DMA-BUF. Keep
        // that exact slot; picking another unrendered slot can present stale
        // pixels and cause a spurious swapchain rollback each frame.
        if (const auto shm = STATE.buffer->shm(); shm.success && shm.format == m_owner->m_drmFormat &&
            m_owner->m_output->swapchain->contains(STATE.buffer))
            return;
''';assert s.count(old)==1;p.write_text(s.replace(old,new))
