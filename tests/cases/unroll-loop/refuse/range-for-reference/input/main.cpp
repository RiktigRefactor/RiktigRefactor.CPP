#include <initializer_list>

int main() {
    int sum = 0;
    /*|*/for (const auto &n : {1, 2}) {
        sum += n;
    }
    return sum == 3 ? 0 : 1;
}
