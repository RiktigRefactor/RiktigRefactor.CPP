#include "order.h"

int main() {
    Order order(10, 3, 5);
    return order.total() == 25 ? 0 : 1;
}
