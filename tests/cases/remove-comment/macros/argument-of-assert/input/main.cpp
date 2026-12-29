#include <cassert>

int main() {
    int total = 3;
    assert(total == 3 /*[*//* three *//*]*/ && "three");
    return total - 3;
}
