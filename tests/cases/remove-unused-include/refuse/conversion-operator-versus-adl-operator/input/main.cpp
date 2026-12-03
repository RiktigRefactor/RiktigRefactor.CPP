#include "value.h"
#include /*|*/"compare.h"

int main() {
    money::Amount first{1};
    money::Amount second{2};
    return first == second ? 0 : 1;
}
