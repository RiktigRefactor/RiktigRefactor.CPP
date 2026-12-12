#include "order.h"

int Order::discounted() const {
    return price * quantity - discount;
}

int Order::total() const {
    int result = discounted();
    return result;
}
