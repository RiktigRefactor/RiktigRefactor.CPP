#include /*|*/"packed.h"

struct Mixed {
    char tag;
    int value;
};

int main() {
    return sizeof(Mixed) == 5 ? 0 : 1;
}
