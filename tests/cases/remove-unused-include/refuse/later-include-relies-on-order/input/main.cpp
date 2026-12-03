#include /*|*/"base.h"
#include "derived.h"

int main() {
    Derived derived{{1}, 2};
    return derived.id + derived.extra == 3 ? 0 : 1;
}
