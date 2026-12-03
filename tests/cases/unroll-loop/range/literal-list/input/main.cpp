#include <initializer_list>

int main() {
    int sum = 0;
    /*|*/for (auto n : {1, 2, 3}) {
        sum += n;
    }
    return sum == 6 ? 0 : 1;
}
