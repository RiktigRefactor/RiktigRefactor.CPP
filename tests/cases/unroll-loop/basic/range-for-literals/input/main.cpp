#include <initializer_list>

int main() {
    int sum = 0;
    /*|*/for (auto n : {1, 2, 3}) {
        sum = sum * 10 + n;
    }
    return sum == 123 ? 0 : 1;
}
