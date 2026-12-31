#!/usr/bin/env python3
# Opt-in reuse of one capture framebuffer per screenshare session. Keep the
# permission snapshot (m_tempFB), redaction, transform, cursor overlay, color
# conversion, damage and readback behavior exactly as the original renderer.
from pathlib import Path
base=Path('/tmp/hyprland/src/managers/screenshare')
def patch(p,old,new):
    p=base/p;s=p.read_text()
    if s.count(old)!=1: raise SystemExit(f'unexpected {p.name}: {old[:60]!r}')
    p.write_text(s.replace(old,new,1))
patch('ScreenshareManager.hpp','        SP<Render::IFramebuffer> m_tempFB;','        SP<Render::IFramebuffer> m_tempFB;\n        SP<Render::IFramebuffer> m_shmCaptureFB; // per-session, never the permission snapshot')
patch('ScreenshareFrame.cpp','#include "../../render/OpenGL.hpp"','#include "../../render/OpenGL.hpp"\n#include "../../helpers/env/Env.hpp"')
patch('ScreenshareFrame.cpp','''    auto       outFB = g_pHyprRenderer->createFB();
    outFB->alloc(m_bufferSize.x, m_bufferSize.y, shm.format);
    outFB->setImageDescription(NColorManagement::DEFAULT_SRGB_IMAGE_DESCRIPTION);''','''    static const bool reuseCaptureFB = Env::envEnabled("WEBTOP_REUSE_CAPTURE_FB");
    SP<Render::IFramebuffer> outFB;
    if (reuseCaptureFB && m_session->m_type == SHARE_MONITOR) {
        if (!m_session->m_shmCaptureFB)
            m_session->m_shmCaptureFB = g_pHyprRenderer->createFB();
        outFB = m_session->m_shmCaptureFB;
    } else
        outFB = g_pHyprRenderer->createFB();
    if (!outFB->alloc(m_bufferSize.x, m_bufferSize.y, shm.format))
        return false;
    outFB->setImageDescription(NColorManagement::DEFAULT_SRGB_IMAGE_DESCRIPTION);''')
