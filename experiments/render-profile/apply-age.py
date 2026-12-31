#!/usr/bin/env python3
# Experimental downstream patch for the pinned Aquamarine source only.
from pathlib import Path
import shutil
base=Path('/tmp/aquamarine')
header=base/'include/aquamarine/allocator/Swapchain.hpp'
source=base/'src/allocator/Swapchain.cpp'
def replace(s,old,new):
    if s.count(old)!=1: raise SystemExit(f'unexpected source: {old[:70]!r}')
    return s.replace(old,new,1)
shutil.copyfile('/tmp/SHMAge.hpp',header.parent/'SHMAge.hpp')
s=header.read_text();s=replace(s,'#include "Allocator.hpp"','#include "Allocator.hpp"\n#include "SHMAge.hpp"');s=replace(s,'        friend class CGBMBuffer;','        SHMAge shmAge; // experimental, appended to preserve existing field offsets\n\n        friend class CGBMBuffer;');header.write_text(s)
s=source.read_text();s=replace(s,'        buffers.clear();\n        options = options_;','        buffers.clear();\n        shmAge.reset(0);\n        options = options_;');s=replace(s,'    // A nested Wayland compositor owns a submitted','    const bool shm = allocator->type() == AQ_ALLOCATOR_TYPE_SHM;\n    if (shm) shmAge.begin();\n\n    // A nested Wayland compositor owns a submitted');s=replace(s,'        lastAcquired = candidate;\n\n        if (age)\n            *age = options.length; // we always just rotate','        const int actualAge = shm ? shmAge.acquire(candidate, lastAcquired) : static_cast<int>(options.length);\n        lastAcquired = candidate;\n\n        if (age)\n            *age = actualAge;');s=replace(s,'    buffers = std::move(bfs);','    buffers = std::move(bfs);\n    if (allocator->type() == AQ_ALLOCATOR_TYPE_SHM) shmAge.reset(buffers.size());');s=replace(s,'    if (newSize == buffers.size())\n        return true;','    if (newSize == buffers.size())\n        return true;\n\n    if (allocator->type() == AQ_ALLOCATOR_TYPE_SHM) shmAge.reset(newSize);');s=replace(s,'void Aquamarine::CSwapchain::rollback() {\n    lastAcquired--;','void Aquamarine::CSwapchain::rollback() {\n    if (allocator && allocator->type() == AQ_ALLOCATOR_TYPE_SHM) {\n        lastAcquired = shmAge.rollback(lastAcquired);\n        return;\n    }\n    lastAcquired--;');source.write_text(s)
