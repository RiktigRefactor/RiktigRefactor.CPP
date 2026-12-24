#pragma once

namespace {
struct Local {
    static int /*|*/next() {
        static int n = 0;
        return ++n;
    }
};
}

struct Shared {};
