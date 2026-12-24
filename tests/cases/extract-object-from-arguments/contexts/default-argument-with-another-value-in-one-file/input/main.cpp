constexpr int standardPrice = 5;
#include "total.h"

int cheap();

int main() { return cheap() == 6 && total(3) == 15 ? 0 : 1; }
