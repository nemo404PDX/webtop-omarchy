#!/usr/bin/env python3
"""Keep the capture optimizations while making per-frame diagnostic files opt-in."""
from pathlib import Path
p=Path('/tmp/hyprland/src/managers/screenshare/ScreenshareFrame.cpp')
s=p.read_text()
def patch(old,new):
    global s
    assert s.count(old)==1,old
    s=s.replace(old,new,1)
patch('    static const bool verifyTrial = Env::envEnabled("WEBTOP_VERIFY_CAPTURE_DAMAGE");',
      '    static const bool verifyTrial = Env::envEnabled("WEBTOP_VERIFY_CAPTURE_DAMAGE");\n    static const bool traceCapture = verifyTrial || Env::envEnabled("WEBTOP_TRACE_CAPTURE");')
patch('    if (damageTrial && m_session->m_type == SHARE_MONITOR) {',
      '    if (traceCapture && damageTrial && m_session->m_type == SHARE_MONITOR) {')
patch('    if (readbackTrial && m_tracksClientDamage && m_session->m_type == SHARE_MONITOR) {',
      '    if (traceCapture && readbackTrial && m_tracksClientDamage && m_session->m_type == SHARE_MONITOR) {')
p.write_text(s)
