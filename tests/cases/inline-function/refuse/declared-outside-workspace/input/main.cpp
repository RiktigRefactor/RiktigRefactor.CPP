#include <cstdlib>

int main() {
    int r = std::/*|*/abs(-3);
    return r == 3 ? 0 : 1;
}
