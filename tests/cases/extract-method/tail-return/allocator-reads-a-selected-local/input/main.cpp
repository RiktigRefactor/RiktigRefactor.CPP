#include <cstddef>
#include <cstdio>
#include <memory>
#include <vector>

int **watched;

template <class T> struct Reporting {
    using value_type = T;
    Reporting() = default;
    template <class U> Reporting(const Reporting<U> &) {}
    T *allocate(std::size_t count) { return std::allocator<T>().allocate(count); }
    void deallocate(T *memory, std::size_t count) {
        if (*watched) {
            std::printf("%d\n", **watched);
        }
        std::allocator<T>().deallocate(memory, count);
    }
};

int f(int k) {
    int *slot = nullptr;
    watched = &slot;
    std::vector<int, Reporting<int>> numbers(3);
    /*[*/int local = k + 1;
    slot = &local;
    return 0;/*]*/
}

int main() { return f(1); }
