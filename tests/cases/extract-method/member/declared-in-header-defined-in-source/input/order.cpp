#include "order.h"

int Order::total() const {
    int result = /*[*/price * quantity - discount/*]*/;
    return result;
}
