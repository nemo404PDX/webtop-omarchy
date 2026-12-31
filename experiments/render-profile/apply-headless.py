#!/usr/bin/env python3
# Opt-in headless SHM output on the exact source already used by Webtop.
from pathlib import Path
root=Path('/tmp/aquamarine/src')
def patch(path,old,new):
    p=root/path;s=p.read_text()
    if s.count(old)!=1: raise SystemExit(f'unexpected {path}: {old[:60]!r}')
    p.write_text(s.replace(old,new,1))
patch('backend/Backend.cpp', '        if (hasWayland && !primaryAllocator)\n            primaryAllocator = CSHMAllocator::create(self);', '''        const bool hasHeadless = std::ranges::any_of(implementations, [](const auto& impl) { return impl->type() == AQ_BACKEND_HEADLESS; });
        if (!primaryAllocator && (hasWayland || (hasHeadless && envEnabled("AQ_WEBTOP_HEADLESS_SHM"))))
            primaryAllocator = CSHMAllocator::create(self);''')
patch('backend/Headless.cpp','    // formats probably supported by EGL', '''    // The software allocator implements only these two 32-bit Wayland formats.
    if (backend->primaryAllocator && backend->primaryAllocator->type() == AQ_ALLOCATOR_TYPE_SHM)
        return {SDRMFormat{.drmFormat = DRM_FORMAT_XRGB8888, .modifiers = {DRM_FORMAT_INVALID}},
                SDRMFormat{.drmFormat = DRM_FORMAT_ARGB8888, .modifiers = {DRM_FORMAT_INVALID}}};

    // formats probably supported by EGL''')
