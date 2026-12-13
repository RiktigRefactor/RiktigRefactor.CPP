#include <vector>

int main() {
    std::vector<int> values(3);
    auto count = /*[*/values.size()/*]*/;
    return count == 3 ? 0 : 1;
}
