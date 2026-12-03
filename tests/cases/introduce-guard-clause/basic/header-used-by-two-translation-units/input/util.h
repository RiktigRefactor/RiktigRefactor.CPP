#pragma once

inline void record(int &sink, bool enabled) {
    sink += 1;
    /*|*/if (enabled) {
        sink += 10;
    }
}
