typedef long long Count;

namespace inventory {
typedef int Count;

static ::Count halved(::Count total) {
    return total / 2;
}

long long half(::Count total) {
    return halved(total);
}
} // namespace inventory

int main() { return inventory::half(6000000000LL) == 3000000000LL ? 0 : 1; }
