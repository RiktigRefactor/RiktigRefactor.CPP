#pragma once

namespace {
struct Tally {
    int count() {
        int total = 1;
        /*[*/bump(total);/*]*/
        return total;
    }
};
} // namespace
