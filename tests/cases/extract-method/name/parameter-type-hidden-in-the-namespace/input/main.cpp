typedef long long Count;

namespace inventory {
typedef int Count;

long long half(::Count total) {
    return /*[*/total / 2/*]*/;
}
} // namespace inventory

int main() { return inventory::half(6000000000LL) == 3000000000LL ? 0 : 1; }
