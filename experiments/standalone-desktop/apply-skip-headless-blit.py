#!/usr/bin/env python3
"""Only omit the final staging draw for a capture-only headless SHM output.
A successful mirror refresh is mandatory; real mirrors and fake frames retain
the normal staging path. Preserve buffer submission, synchronization and cleanup.
"""
from pathlib import Path
base = Path('/tmp/hyprland/src/render')
def patch(file, old, new):
    p = base/file
    s = p.read_text()
    if s.count(old) != 1:
        raise SystemExit(f'unexpected {file}: {old[:80]!r}')
    p.write_text(s.replace(old, new, 1))
patch('OpenGL.hpp', '        void end();', '        bool end(bool skipUnusedOutputBlit = false);')
patch('OpenGL.cpp', 'void CHyprOpenGLImpl::end() {', 'bool CHyprOpenGLImpl::end(bool skipUnusedOutputBlit) {\n    bool mirrorUpdated = false;')
patch('OpenGL.cpp', '                Screenshare::mgr()->noteMirrorDamage(PMONITOR.lock(), m_renderData.finalDamage);', '                Screenshare::mgr()->noteMirrorDamage(PMONITOR.lock(), m_renderData.finalDamage);\n                mirrorUpdated = true;')
p = base/'OpenGL.cpp'
s = p.read_text()
start = s.index('        const auto TEX = g_pHyprRenderer->m_renderData.currentFB->getTexture();', s.index('bool CHyprOpenGLImpl::end('))
end = s.index('        g_pHyprRenderer->m_renderData.useNearestNeighbor = false;', start)
draw = s[start:end].rstrip()
s = s[:start] + '''        // The headless backend has no scanout consumer. Keep the mirror draw above
        // and fall back to the original draw if the mirror was not refreshed.
        if (!(skipUnusedOutputBlit && mirrorUpdated)) {
''' + '\n'.join('    '+line if line else '' for line in draw.splitlines()) + '\n        } else {\n            // Keep the expected output binding, but do not submit a redundant draw.\n            g_pHyprRenderer->bindFB(g_pHyprRenderer->m_renderData.outFB);\n        }\n\n' + s[end:]
start=s.index('bool CHyprOpenGLImpl::end(')
end=s.index('\n}', start)
s=s[:end]+'\n    return mirrorUpdated;'+s[end:]
p.write_text(s)
patch('GLRenderer.cpp', '    const bool captureOnly = skipHeadlessReadback && m_renderMode == RENDER_MODE_NORMAL && PMONITOR && PMONITOR->m_output &&', '''    static const bool skipHeadlessBlit = Env::envEnabled("WEBTOP_SKIP_UNUSED_HEADLESS_BLIT");
    static const bool traceHeadlessBlit = Env::envEnabled("WEBTOP_TRACE_HEADLESS_BLIT");
    const bool captureOnly = skipHeadlessReadback && m_renderMode == RENDER_MODE_NORMAL && PMONITOR && PMONITOR->m_output &&
        PMONITOR->m_mirrors.empty() && !PMONITOR->m_mirrorOf &&''')
patch('GLRenderer.cpp', '    auto cleanup = CScopeGuard([this, captureOnly]() {', '''    bool mirrorUpdated = false;
    auto cleanup = CScopeGuard([this, captureOnly, &mirrorUpdated]() {''')
patch('GLRenderer.cpp', '            if (captureOnly)', '            if (captureOnly && mirrorUpdated)')
patch('GLRenderer.cpp', '''    if (m_renderMode != RENDER_MODE_TO_BUFFER_READ_ONLY)
        g_pHyprOpenGL->end();
    else {''', '''    if (m_renderMode != RENDER_MODE_TO_BUFFER_READ_ONLY) {
        mirrorUpdated = g_pHyprOpenGL->end(captureOnly && skipHeadlessBlit);
        if (traceHeadlessBlit && captureOnly) {
            if (auto* log = std::fopen("/tmp/webtop-headless-blit.log", "a")) {
                std::fprintf(log, "eligible=1 mirror=%d skipped=%d\\n", int(mirrorUpdated), int(mirrorUpdated && skipHeadlessBlit));
                std::fclose(log);
            }
        }
    } else {''')
patch('GLRenderer.cpp', '#include <aquamarine/backend/Backend.hpp>', '#include <aquamarine/backend/Backend.hpp>\n#include <cstdio>')
