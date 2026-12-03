#pragma once

inline constexpr int retry_limit = 3;

inline int retries_left(int used) {
    return retry_limit - used;
}

int more_retries(int used);
