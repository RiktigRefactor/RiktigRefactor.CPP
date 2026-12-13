#include <vector>

int main() {
    std::vector<int> values(3);
    auto count = values.size();
    auto doubled = /*[*/count * 2/*]*/;
    return doubled == 6 ? 0 : 1;
}
