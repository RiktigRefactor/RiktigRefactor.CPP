#pragma once

inline int retries_left(int used) {
    return /*[*/3/*]*/ - used;
}

int more_retries(int used);
