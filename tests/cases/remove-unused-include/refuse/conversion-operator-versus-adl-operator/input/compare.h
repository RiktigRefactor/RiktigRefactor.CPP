#pragma once

namespace money {
inline bool operator==(const Amount &left, const Amount &right) {
    return left.cents + 1 == right.cents;
}
} // namespace money
