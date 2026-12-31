#pragma once
#include <cstdint>
#include <cstddef>
#include <limits>
#include <vector>
// Age is the number of successful acquisitions since the slot was last used,
// not the pool length. A new or invalidated slot has age 0 (full redraw).
// Rollback cannot undo an already advanced compositor damage ring, so it
// invalidates every age and restores the pre-acquire rotation position.
class SHMAge {
    std::vector<uint64_t> last;
    uint64_t serial = 0;
    int previous = -1;
public:
    void reset(size_t n) { last.assign(n,0); serial=0; previous=-1; }
    void begin() { previous=-1; }
    int acquire(size_t slot,int prior) {
        if(slot>=last.size())return 0;
        if(serial==std::numeric_limits<uint64_t>::max())reset(last.size());
        previous=prior;
        auto age=last[slot] ? serial+1-last[slot] : 0;
        last[slot]=++serial;
        return age>static_cast<uint64_t>(std::numeric_limits<int>::max())?0:static_cast<int>(age);
    }
    int rollback(int current) {
        int restore=previous<0?current:previous;
        reset(last.size());
        return restore;
    }
};
