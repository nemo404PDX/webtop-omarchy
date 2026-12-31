#!/usr/bin/env python3
"""Opt-in completion-timed stage and element profiling on pinned Hyprland.
Synchronization deliberately disturbs normal scheduling; not a throughput test.
"""
from pathlib import Path
base = Path('/tmp/hyprland/src/render')
(base/'WebtopSceneProfile.hpp').write_text(Path('/tmp/SceneProfile.hpp').read_text())
def patch(file, old, new):
    p=base/file
    s=p.read_text()
    if s.count(old)!=1: raise SystemExit(f'unexpected {file}: {old[:80]!r}')
    p.write_text(s.replace(old,new,1))
patch('GLRenderer.cpp', '#include "GLRenderer.hpp"', '#include "GLRenderer.hpp"\n#include "WebtopSceneProfile.hpp"')
patch('GLRenderer.cpp', '    g_pHyprRenderer->m_renderData.damage = m_renderPass.render(g_pHyprRenderer->m_renderData.damage);', '''    {
        const bool normal = m_renderMode == RENDER_MODE_NORMAL;
        WebtopSceneProfile::normalScene = normal;
        WebtopSceneProfile::Scope scene(normal ? "normal_scene" : "capture_scene", WebtopSceneProfile::mode() == 1);
        g_pHyprRenderer->m_renderData.damage = m_renderPass.render(g_pHyprRenderer->m_renderData.damage);
        WebtopSceneProfile::normalScene = false;
    }''')
patch('OpenGL.cpp', '#include "OpenGL.hpp"', '#include "OpenGL.hpp"\n#include "WebtopSceneProfile.hpp"')
patch('OpenGL.cpp', 'bool CHyprOpenGLImpl::saveBufferForMirror(const CBox& box) {', '''bool CHyprOpenGLImpl::saveBufferForMirror(const CBox& box) {
    WebtopSceneProfile::Scope mirror("normal_mirror", WebtopSceneProfile::mode() == 1);''')
patch('pass/Pass.cpp', '#include "Pass.hpp"', '#include "Pass.hpp"\n#include "../WebtopSceneProfile.hpp"\n#include "SurfacePassElement.hpp"\n#include "../../desktop/view/LayerSurface.hpp"')
patch('pass/Pass.cpp', '        g_pHyprRenderer->draw(el.element, el.elementDamage);', '''        const bool measure = WebtopSceneProfile::mode() == 2 && WebtopSceneProfile::normalScene;
        const char* label = el.element->passName();
        if (measure && el.element->type() == EK_SURFACE) {
            const auto& data = static_cast<CSurfacePassElement*>(el.element.get())->m_data;
            if (data.pWindow)
                label = data.popup ? "surface_window_popup" : data.mainSurface ? "surface_window_main" : "surface_window_sub";
            else if (data.pLS) {
                switch (data.pLS->m_layer) {
                    case 0: label = "surface_layer_background"; break;
                    case 1: label = "surface_layer_bottom"; break;
                    case 2: label = "surface_layer_top"; break;
                    case 3: label = "surface_layer_overlay"; break;
                    default: label = "surface_layer_other"; break;
                }
            } else label = "surface_other";
        }
        WebtopSceneProfile::Scope profile(label, measure);
        if (profile.enabled) {
            profile.liveBlur = el.element->needsLiveBlurCached;
            profile.preBlur = el.element->needsPrecomputeBlurCached;
            el.elementDamage.forEachRect([&](const auto& r) {
                profile.pixels += int64_t(r.x2-r.x1)*int64_t(r.y2-r.y1);
                profile.rects++;
            });
        }
        g_pHyprRenderer->draw(el.element, el.elementDamage);''')

patch('pass/Pass.cpp', '    if (g_pHyprRenderer->m_renderData.noSimplify || willDisableSimplification) {', '''    if (WebtopSceneProfile::mode() == 3 && WebtopSceneProfile::normalScene) {
        const bool state = g_pHyprRenderer->m_renderData.noSimplify;
        const char* label = state ? (willDisableSimplification ? "normal_bypass_state_and_element" : "normal_bypass_state") :
                                    (willDisableSimplification ? "normal_bypass_element" : "normal_simplify_allowed");
        if (auto* f = WebtopSceneProfile::logFile())
            std::fprintf(f, "%llu,%s,0,0,0,0,0,0\\n", (unsigned long long)WebtopSceneProfile::ns(CLOCK_MONOTONIC), label);
    }
    if (g_pHyprRenderer->m_renderData.noSimplify || willDisableSimplification) {''')
