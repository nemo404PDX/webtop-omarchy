#!/usr/bin/env python3
# For the independent virtual output only, the headless backend has no
# scanout consumer: its commit does not inspect pixels. When an actual
# monitor screencopy is pending, the renderer maintains a separate mirror
# texture and the normal copyShm() path produces the capture client's buffer.
# Skip the redundant backing-buffer readback only for that exact case.
from pathlib import Path
p=Path('/tmp/hyprland/src/render/GLRenderer.cpp');s=p.read_text()
def patch(old,new):
    global s
    if s.count(old)!=1: raise SystemExit('Unexpected pinned renderer: '+old[:60])
    s=s.replace(old,new,1)
patch('#include <aquamarine/output/Output.hpp>','#include <aquamarine/output/Output.hpp>\n#include <aquamarine/backend/Backend.hpp>\n#include "../helpers/env/Env.hpp"\n#include "../managers/screenshare/ScreenshareManager.hpp"')
patch('''    auto cleanup = CScopeGuard([this]() {
        if (m_currentRenderbuffer)
            m_currentRenderbuffer->unbind();''','''    static const bool skipHeadlessReadback = Env::envEnabled("WEBTOP_SKIP_UNUSED_HEADLESS_READBACK");
    const bool captureOnly = skipHeadlessReadback && m_renderMode == RENDER_MODE_NORMAL && PMONITOR && PMONITOR->m_output &&
        PMONITOR->m_output->getBackend() && PMONITOR->m_output->getBackend()->type() == Aquamarine::AQ_BACKEND_HEADLESS &&
        m_currentBuffer && m_currentBuffer->shm().success && Screenshare::mgr()->outputNeedsCopyFB(PMONITOR.lock());
    auto cleanup = CScopeGuard([this, captureOnly]() {
        if (m_currentRenderbuffer) {
            if (captureOnly)
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0); // same unbind as CGLFramebuffer
            else
                m_currentRenderbuffer->unbind();
        }''')
p.write_text(s)
