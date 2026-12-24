#include <cstdio>
#include <memory>

struct Show {
    void operator()(int **kept) const { std::printf("%d\n", **kept); }
};

int f(int k) {
    int *slot = nullptr;
    std::unique_ptr<int *, Show> show(&slot);
    /*[*/int local = k + 1;
    slot = &local;
    return 0;/*]*/
}

int main() { return f(1); }
