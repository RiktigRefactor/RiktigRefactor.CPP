#include /*|*/"feature.h"

#ifdef FEATURE_ENABLED
const int answer = 1;
#else
const int answer = 2;
#endif

int main() {
    return answer == 1 ? 0 : 1;
}
