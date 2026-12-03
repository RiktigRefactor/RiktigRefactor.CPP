#include "util.h"

int more_retries(int used) {
    return retries_left(used) + 1;
}
