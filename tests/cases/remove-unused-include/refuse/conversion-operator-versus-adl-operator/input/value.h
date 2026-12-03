#pragma once

namespace money {
struct Amount {
    int cents;
    operator int() const {
        return cents;
    }
};
} // namespace money
