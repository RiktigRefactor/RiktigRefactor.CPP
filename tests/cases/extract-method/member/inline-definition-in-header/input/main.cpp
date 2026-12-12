#include "length.h"

int metres(const Length &length);

int main() {
    Length length(3000);
    return length.in(10) == 300 && metres(length) == 3 ? 0 : 1;
}
