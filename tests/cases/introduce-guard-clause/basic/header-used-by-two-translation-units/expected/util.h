#pragma once

inline void record(int &sink, bool enabled) {
    sink += 1;
    if (!enabled) return;
    sink += 10;
}
