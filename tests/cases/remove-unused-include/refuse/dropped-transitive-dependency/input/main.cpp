#include /*|*/"wrapper.h"

int main() {
    Celsius boiling{100};
    return boiling.degrees == 100 ? 0 : 1;
}
