typedef long Count;

namespace inventory {
namespace parts {
typedef signed char Count;
}

int doubled(long number) {
    using namespace parts;
    ::Count stored = number + 1000;
    long result = 0;
    [](long &result, ::Count stored) {
        result = stored * 2;
    }(result, stored);
    return static_cast<int>(result);
}
} // namespace inventory

int main() { return inventory::doubled(1) == 2002 ? 0 : 1; }
