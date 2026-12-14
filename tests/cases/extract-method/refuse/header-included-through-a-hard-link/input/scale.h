#pragma once

namespace {
struct Scale {
    int factor = 2;
    long long apply(long long offset) {
        auto constant = K;
        long long scaled = /*[*/constant * factor/*]*/;
        return scaled + offset;
    }
};
} // namespace
