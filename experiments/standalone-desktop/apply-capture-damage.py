#!/usr/bin/env python3
"""Experimental capture FBO damage reuse; never request partial client copies.
Validate by re-rendering full frames and comparing bytes in isolated fixtures.
"""
from pathlib import Path
base = Path('/tmp/hyprland/src')
def patch(path, old, new):
    p = base/path
    s = p.read_text()
    if s.count(old) != 1:
        raise SystemExit(f'unexpected {path}: {old[:80]!r}')
    p.write_text(s.replace(old, new, 1))
manager = 'managers/screenshare/ScreenshareManager.hpp'
frame = 'managers/screenshare/ScreenshareFrame.cpp'
patch(manager, '        SP<Render::IFramebuffer> m_shmCaptureFB; // per-session, never the permission snapshot', '''        SP<Render::IFramebuffer> m_shmCaptureFB; // per-session, never the permission snapshot
        CRegion m_captureDamage;
        bool m_captureCanReuse = false;
        bool m_captureHasUpdate = false;''')
patch(manager, '        void                    onOutputCommit(PHLMONITOR monitor);', '''        void                    onOutputCommit(PHLMONITOR monitor);
        void                    noteMirrorDamage(PHLMONITOR monitor, const CRegion& damage);''')
patch(manager, '        bool                    m_isFirst       = false;', '''        bool                    m_isFirst       = false;
        bool                    m_partialCapture = false;
        CRegion                 m_captureRenderDamage;''')
patch('managers/screenshare/ScreenshareManager.cpp', 'void CScreenshareManager::onOutputCommit(PHLMONITOR monitor) {', '''void CScreenshareManager::noteMirrorDamage(PHLMONITOR monitor, const CRegion& damage) {
    // Accumulate the actual mirror writes, not merely the most recent damage.
    for (const auto& session : m_sessions) {
        if (session && session->isActive() && session->m_monitor == monitor && session->m_type == SHARE_MONITOR) {
            session->m_captureDamage.add(damage);
            session->m_captureHasUpdate = true;
        }
    }
}

void CScreenshareManager::onOutputCommit(PHLMONITOR monitor) {''')
patch('render/OpenGL.cpp', '''            if (saveBufferForMirror(monbox))
                g_pHyprRenderer->m_renderData.pMonitor->resources()->markMirrorFBUpdated();
            else''', '''            if (saveBufferForMirror(monbox)) {
                g_pHyprRenderer->m_renderData.pMonitor->resources()->markMirrorFBUpdated();
                Screenshare::mgr()->noteMirrorDamage(PMONITOR.lock(), m_renderData.finalDamage);
            } else''')
# Clear all reuse state across mode/size changes, and after non-SHM capture.
patch('managers/screenshare/ScreenshareSession.cpp', 'void CScreenshareSession::calculateConstraints() {', '''void CScreenshareSession::calculateConstraints() {
    m_captureCanReuse = false;
    m_captureHasUpdate = false;
    m_captureDamage.clear();''')
patch(frame, 'bool CScreenshareFrame::copyDmabuf() {', '''bool CScreenshareFrame::copyDmabuf() {
    m_session->m_captureCanReuse = false;''')
patch(frame, '#include "../../helpers/env/Env.hpp"', '#include "../../helpers/env/Env.hpp"\n#include <cstdio>\n#include <cstring>')
patch(frame, '''        {0, 0, PMONITOR->m_pixelSize.x, PMONITOR->m_pixelSize.y});
    g_pHyprRenderer->m_renderData.renderModif.enabled = OLD;''', '''        m_partialCapture ? m_captureRenderDamage : CRegion{0, 0, PMONITOR->m_pixelSize.x, PMONITOR->m_pixelSize.y});
    g_pHyprRenderer->m_renderData.renderModif.enabled = OLD;''')
# draw's clear uses current render data damage. Keep upstream permission/overlay
# and masking paths intact, and never reuse pixels if they applied previously.
patch(frame, '''    if (!outFB->alloc(m_bufferSize.x, m_bufferSize.y, shm.format))
        return false;''', '''    const bool sameFB = outFB->isAllocated() && outFB->m_size == m_bufferSize && outFB->m_drmFormat == shm.format;
    if (!outFB->alloc(m_bufferSize.x, m_bufferSize.y, shm.format))
        return false;''')
patch(frame, '''    if (!g_pHyprRenderer->beginFullFakeRender(PMONITOR, m_damage, outFB)) {''', '''    static const bool damageTrial = Env::envEnabled("WEBTOP_CAPTURE_DAMAGE");
    static const bool verifyTrial = Env::envEnabled("WEBTOP_VERIFY_CAPTURE_DAMAGE");
    const auto permission = g_pDynamicPermissionManager->clientPermissionMode(m_session->m_client, PERMISSION_TYPE_SCREENCOPY);
    const bool hasRedaction = std::ranges::any_of(Desktop::layerState()->layers(), [](const auto& l) { return l->m_ruleApplicator->noScreenShare().valueOrDefault(); }) ||
                              std::ranges::any_of(Desktop::windowState()->windows(), [](const auto& w) { return w->m_ruleApplicator && w->m_ruleApplicator->noScreenShare().valueOrDefault(); });
    const bool eligible = damageTrial && reuseCaptureFB && m_session->m_type == SHARE_MONITOR && !m_overlayCursor && !hasRedaction &&
                          permission == PERMISSION_RULE_ALLOW_MODE_ALLOW && !m_session->m_tempFB && PMONITOR->m_transform == WL_OUTPUT_TRANSFORM_NORMAL &&
                          PMONITOR->m_pixelSize == m_bufferSize && PMONITOR->resources()->hasMirrorFB() &&
                          !(PROTO::colorManagement && PROTO::colorManagement->isClientCMAware(m_session->m_client));
    m_captureRenderDamage = m_session->m_captureDamage.copy().intersect(0, 0, m_bufferSize.x, m_bufferSize.y);
    // The capture texture uses the same unrotated output coordinates. Expand
    // slightly for filtering; if uncertainty remains, compare to a full render.
    m_captureRenderDamage.expand(2).intersect(0, 0, m_bufferSize.x, m_bufferSize.y);
    int64_t area = 0;
    m_captureRenderDamage.forEachRect([&](const auto& r) { area += int64_t(r.x2-r.x1)*(r.y2-r.y1); });
    const int64_t fullArea = int64_t(m_bufferSize.x)*int64_t(m_bufferSize.y);
    m_partialCapture = eligible && sameFB && !m_isFirst && m_session->m_captureCanReuse && m_session->m_captureHasUpdate && area > 0 && area < fullArea;
    m_session->m_captureCanReuse = false; // errors and alternate paths invalidate
    if (damageTrial && m_session->m_type == SHARE_MONITOR) {
        if (auto* log = std::fopen("/tmp/webtop-capture-damage.log", "a")) {
            std::fprintf(log, "WEBTOP_CAPTURE_DAMAGE eligible=%d partial=%d overlay=%d redaction=%d area=%lld full=%lld\\n", int(eligible), int(m_partialCapture), int(m_overlayCursor), int(hasRedaction), (long long)area, (long long)fullArea);
            std::fclose(log);
        }
    }
    CRegion actualDamage = m_partialCapture ? m_captureRenderDamage : m_damage;
    if (!g_pHyprRenderer->beginFullFakeRender(PMONITOR, actualDamage, outFB)) {''')
patch(frame, '''    g_pHyprRenderer->m_renderData.pMonitor.reset();

    if (!readSucceeded) {''', '''    // In the proof mode, compare the entire client-visible buffer against a
    // fresh upstream full render. Full render replaces any mismatched result;
    // no pixel content or hashes leave the process. Never deploy this fixture
    // mode against a personal desktop.
    if (m_partialCapture && verifyTrial && readSucceeded) {
        auto [ptr, fmt, len] = m_buffer->beginDataPtr(0);
        const size_t bytes = size_t(shm.stride) * size_t(m_bufferSize.y);
        if (!ptr || bytes > len) return false;
        std::vector<uint8_t> observed(ptr, ptr + bytes);
        m_partialCapture = false;
        if (!g_pHyprRenderer->beginFullFakeRender(PMONITOR, m_damage, outFB)) return false;
        render();
        g_pHyprRenderer->m_renderData.blockScreenShader = true;
        g_pHyprRenderer->endRender();
        readSucceeded = outFB->readPixels(m_buffer, 0, 0, m_bufferSize.x, m_bufferSize.y);
        const bool match = readSucceeded && std::memcmp(observed.data(), ptr, bytes) == 0;
        if (auto* log = std::fopen("/tmp/webtop-capture-damage.log", "a")) {
            std::fprintf(log, "WEBTOP_CAPTURE_VERIFY match=%d\\n", int(match));
            std::fclose(log);
        }
    }
    g_pHyprRenderer->m_renderData.pMonitor.reset();

    if (!readSucceeded) {''')
patch(frame, '''    if (!m_copied) {
        LOGM(Log::TRACE, "Copied frame via shm");''', '''    m_session->m_captureDamage.clear();
    m_session->m_captureHasUpdate = false;
    m_session->m_captureCanReuse = eligible;
    if (!m_copied) {
        LOGM(Log::TRACE, "Copied frame via shm");''')
