#!/usr/bin/env python3
"""Proof-only ext-image-copy capture: damage for the frame and each SHM slot.
Apply after apply-capture-damage.py. Never assume the client reused last frame.
"""
from pathlib import Path
base=Path('/tmp/hyprland/src')
def patch(path,old,new):
    p=base/path;s=p.read_text()
    if s.count(old)!=1: raise SystemExit(f'unexpected {path}: {old[:90]!r}')
    p.write_text(s.replace(old,new,1))
manager='managers/screenshare/ScreenshareManager.hpp'
frame='managers/screenshare/ScreenshareFrame.cpp'
patch(manager, '        bool m_captureHasUpdate = false;', '''        bool m_captureHasUpdate = false;
        struct SReadbackSlot {
            WP<IHLBuffer> buffer;
            CRegion pending;
            uint64_t sequence = 0;
        };
        std::vector<SReadbackSlot> m_readbackSlots;
        uint64_t m_readbackSequence = 0;''')
patch(manager,'eScreenshareError   share(SP<IHLBuffer> buffer, const CRegion& damage, FScreenshareCallback callback);','eScreenshareError   share(SP<IHLBuffer> buffer, const CRegion& damage, FScreenshareCallback callback, bool tracksClientDamage = false);')
patch(manager,'        CRegion                 m_captureRenderDamage;', '''        CRegion                 m_captureRenderDamage;
        CRegion                 m_clientReadbackDamage;
        bool                    m_tracksClientDamage = false;''')
patch(frame,'eScreenshareError CScreenshareFrame::share(SP<IHLBuffer> buffer, const CRegion& clientDamage, FScreenshareCallback callback) {', '''eScreenshareError CScreenshareFrame::share(SP<IHLBuffer> buffer, const CRegion& clientDamage, FScreenshareCallback callback, bool tracksClientDamage) {''')
patch(frame,'    m_shared   = true;', '''    m_shared   = true;
    m_tracksClientDamage = tracksClientDamage;
    m_clientReadbackDamage = clientDamage;''')
patch('managers/screenshare/ScreenshareSession.cpp','    m_captureDamage.clear();','    m_captureDamage.clear();\n    m_readbackSlots.clear();')
patch(frame,'    m_session->m_captureCanReuse = false;\n    if (done())','    m_session->m_captureCanReuse = false;\n    m_session->m_readbackSlots.clear();\n    if (done())')
# Only the ext protocol provides buffer-local damage; preserve the other
# protocols' full-copy behavior. Advertise session damage at successful ready.
proto='protocols/ImageCopyCapture.cpp'
patch(proto,'''                case RESULT_COPIED: m_resource->sendReady(); break;
                case RESULT_NOT_COPIED: m_resource->sendFailed(EXT_IMAGE_COPY_CAPTURE_FRAME_V1_FAILURE_REASON_UNKNOWN); break;''','''                case RESULT_COPIED:
                    m_frame->damage().forEachRect([&](const auto& r) { m_resource->sendDamage(r.x1, r.y1, r.x2-r.x1, r.y2-r.y1); });
                    m_resource->sendReady();
                    break;
                case RESULT_NOT_COPIED: m_resource->sendFailed(EXT_IMAGE_COPY_CAPTURE_FRAME_V1_FAILURE_REASON_UNKNOWN); break;''')
patch(proto,'''                    break;
            }
        });

        switch (error) {
            case ERROR_NONE: m_captured = true; break;''','''                    break;
            }
        }, true);

        switch (error) {
            case ERROR_NONE: m_captured = true; break;''')
patch(proto,'''    // TODO: see ScreenshareFrame::share() for "add a damage ring for output damage since last shared frame"
    m_resource->sendDamage(0, 0, m_session->m_bufferSize.x, m_session->m_bufferSize.y);

''','')
# m_damage remains the full region until after verification and before ready.
patch(frame,'''    bool readSucceeded = true;
    m_damage.forEachRect([&](const auto& rect) {''','''    static const bool readbackTrial = Env::envEnabled("WEBTOP_PARTIAL_READBACK");
    const bool useReadbackHistory = readbackTrial && m_tracksClientDamage && eligible &&
                                    (shm.format == DRM_FORMAT_XRGB8888 || shm.format == DRM_FORMAT_ARGB8888 ||
                                     shm.format == DRM_FORMAT_XBGR8888 || shm.format == DRM_FORMAT_ABGR8888);
    auto& slots = m_session->m_readbackSlots;
    std::erase_if(slots, [](const auto& slot) { return slot.buffer.expired(); });
    if (!useReadbackHistory) slots.clear();
    const auto priorSlot = std::ranges::find_if(slots, [&](const auto& slot) { return slot.buffer.lock() == m_buffer; });
    const bool knownSlot = priorSlot != slots.end();
    const uint64_t age = knownSlot ? (m_session->m_readbackSequence + 1 - priorSlot->sequence) : 0;
    CRegion sessionDamage = useReadbackHistory && m_partialCapture ? m_captureRenderDamage : m_damage;
    CRegion readDamage = m_damage;
    if (useReadbackHistory && m_partialCapture && knownSlot) {
        readDamage = sessionDamage.copy().add(priorSlot->pending).add(m_clientReadbackDamage).intersect(0, 0, m_bufferSize.x, m_bufferSize.y);
    }
    int64_t readArea = 0;
    readDamage.forEachRect([&](const auto& r) { readArea += int64_t(r.x2-r.x1)*(r.y2-r.y1); });
    const bool partialRead = useReadbackHistory && readArea < fullArea;
    if (readbackTrial && m_tracksClientDamage && m_session->m_type == SHARE_MONITOR) {
        int64_t clientArea = 0;
        m_clientReadbackDamage.copy().intersect(0,0,m_bufferSize.x,m_bufferSize.y).forEachRect([&](const auto& r) {clientArea += int64_t(r.x2-r.x1)*(r.y2-r.y1);});
        if (auto* log = std::fopen("/tmp/webtop-partial-readback.log", "a")) {
            std::fprintf(log, "WEBTOP_READBACK known=%d age=%llu partial=%d pixels=%lld full=%lld client=%lld\\n", int(knownSlot), (unsigned long long)age, int(partialRead), (long long)readArea, (long long)fullArea, (long long)clientArea);
            std::fclose(log);
        }
    }
    bool readSucceeded = true;
    readDamage.forEachRect([&](const auto& rect) {''')
patch(frame,'''    if (m_partialCapture && verifyTrial && readSucceeded) {''','''    if ((m_partialCapture || partialRead) && verifyTrial && readSucceeded) {''')
patch(frame,'''        const bool match = readSucceeded && std::memcmp(observed.data(), ptr, bytes) == 0;
        if (auto* log = std::fopen("/tmp/webtop-capture-damage.log", "a")) {''','''        const bool match = readSucceeded && std::memcmp(observed.data(), ptr, bytes) == 0;
        if (!match) {
            // The full reference has replaced the output; report full damage
            // and forget every buffer's age so nothing stale can be reused.
            sessionDamage = m_damage;
            slots.clear();
        }
        if (readbackTrial && m_tracksClientDamage) {
            if (auto* log = std::fopen("/tmp/webtop-partial-readback.log", "a")) {
                std::fprintf(log, "WEBTOP_READBACK_VERIFY age=%llu partial=%d match=%d\\n", (unsigned long long)age, int(partialRead), int(match));
                std::fclose(log);
            }
        }
        if (auto* log = std::fopen("/tmp/webtop-capture-damage.log", "a")) {''')
patch(frame,'''    m_session->m_captureDamage.clear();
    m_session->m_captureHasUpdate = false;''','''    if (useReadbackHistory) {
        // Track elapsed output damage for all known buffers, independently
        // of the client's hints. Unknown/evicted slots always get full copies.
        ++m_session->m_readbackSequence;
        for (auto& slot : slots) slot.pending.add(sessionDamage);
        auto it = std::ranges::find_if(slots, [&](const auto& slot) { return slot.buffer.lock() == m_buffer; });
        if (it == slots.end()) {
            if (slots.size() >= 16) {
                const auto oldest = std::ranges::min_element(slots, {}, &CScreenshareSession::SReadbackSlot::sequence);
                slots.erase(oldest);
            }
            slots.emplace_back(CScreenshareSession::SReadbackSlot{m_buffer, {}, m_session->m_readbackSequence});
        } else {
            it->pending.clear();
            it->sequence = m_session->m_readbackSequence;
        }
        m_damage = sessionDamage;
    }
    m_session->m_captureDamage.clear();
    m_session->m_captureHasUpdate = false;''')
# Use GLES3 row-length only on validated packed 32-bit SHM formats. All
# existing buffer bounds checks precede this; restore the previous GL state.
gl='render/gl/GLFramebuffer.cpp'
patch(gl,'#include <limits>','#include <limits>\n#include "../../helpers/env/Env.hpp"')
patch(gl,'''    } else {
        for (uint32_t i = 0; i < readHeight; ++i) {''','''    } else if (Env::envEnabled("WEBTOP_STRIDED_READBACK") &&
               (shm.format == DRM_FORMAT_XRGB8888 || shm.format == DRM_FORMAT_ARGB8888 || shm.format == DRM_FORMAT_XBGR8888 || shm.format == DRM_FORMAT_ABGR8888) &&
               PFORMAT->glType == GL_UNSIGNED_BYTE && strideBytes % 4 == 0 && strideBytes / 4 <= size_t(std::numeric_limits<GLint>::max()) &&
               rowBytes == size_t(readWidth)*4 && rowOffset == size_t(offsetX)*4) {
        GLint oldRowLength = 0;
        glGetIntegerv(GL_PACK_ROW_LENGTH, &oldRowLength);
        glPixelStorei(GL_PACK_ROW_LENGTH, GLint(strideBytes / 4));
        glReadPixels(offsetX, offsetY, readWidth, readHeight, glFormat, PFORMAT->glType, pixelData + size_t(offsetY)*strideBytes + rowOffset);
        glPixelStorei(GL_PACK_ROW_LENGTH, oldRowLength);
    } else {
        for (uint32_t i = 0; i < readHeight; ++i) {''')
