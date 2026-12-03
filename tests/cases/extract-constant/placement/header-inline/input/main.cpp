#include "util.h"

int main() {
    return retries_left(1) == 2 && more_retries(1) == 3 ? 0 : 1;
}
