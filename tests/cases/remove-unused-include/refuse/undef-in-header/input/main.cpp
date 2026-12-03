#define FACTOR 2
#include /*|*/"reset.h"

#ifdef FACTOR
const int factor = FACTOR;
#else
const int factor = 1;
#endif

int main() {
    return factor == 1 ? 0 : 1;
}
