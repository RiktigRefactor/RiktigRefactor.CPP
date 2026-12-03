#include <initializer_list>

int main() {
    int sum = 0;
    {
        auto n = 1;
        sum += n;
    }
    {
        auto n = 2;
        sum += n;
    }
    {
        auto n = 3;
        sum += n;
    }
    return sum == 6 ? 0 : 1;
}
