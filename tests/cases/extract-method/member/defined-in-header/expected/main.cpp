#include "price.h"

double shipping(const Price &price);

int main() {
    Price price{100.0};
    return price.gross(0.25) == 125.0 && shipping(price) == 150.0 ? 0 : 1;
}
