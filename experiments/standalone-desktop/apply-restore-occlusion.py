#!/usr/bin/env python3
"""Reset capture-only noSimplify before each normal scene.
Leave legitimate per-element bypasses, fake capture and permission handling intact.
"""
from pathlib import Path
p=Path('/tmp/hyprland/src/render/Renderer.cpp')
s=p.read_text()
old='    m_renderMode          = mode;\n    m_renderData.pMonitor = pMonitor;'
new='''    m_renderMode          = mode;
    // Monitor capture deliberately disables simplification for its own pass.
    // Do not let that state bleed into the next onscreen scene.
    static const bool restoreOcclusion = Env::envEnabled("WEBTOP_RESTORE_OCCLUSION");
    if (restoreOcclusion && mode == RENDER_MODE_NORMAL)
        m_renderData.noSimplify = false;
    m_renderData.pMonitor = pMonitor;'''
assert s.count(old)==1
s=s.replace(old,new,1)
anchor='#include "Renderer.hpp"'
assert s.count(anchor)==1
s=s.replace(anchor,anchor+'\n#include "../helpers/env/Env.hpp"',1)
p.write_text(s)
