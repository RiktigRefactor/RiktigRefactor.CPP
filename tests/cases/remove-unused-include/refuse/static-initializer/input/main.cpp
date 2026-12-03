#include /*|*/"registers.h"

int registered_count();

int main() {
    return registered_count() == 1 ? 0 : 1;
}
