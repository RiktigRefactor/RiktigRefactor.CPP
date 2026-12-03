#include <initializer_list>

int main() {
    int sum = 0;
    {
        auto n = 1;
        sum = sum * 10 + n;
    }
    {
        auto n = 2;
        sum = sum * 10 + n;
    }
    {
        auto n = 3;
        sum = sum * 10 + n;
    }
    return sum == 123 ? 0 : 1;
}
