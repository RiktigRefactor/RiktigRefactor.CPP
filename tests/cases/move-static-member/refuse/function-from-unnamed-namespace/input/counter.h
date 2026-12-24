#pragma once

namespace shared {
}

namespace {
inline int /*|*/next() {
    static int n = 0;
    return ++n;
}
}
