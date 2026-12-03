#include "util.h"

int other();

int main() {
    return twice(4) == 8 && other() == 6 ? 0 : 1;
}
