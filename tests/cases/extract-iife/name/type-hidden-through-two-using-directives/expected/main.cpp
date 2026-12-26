typedef long Count;

namespace inventory {
namespace outer {
namespace inner {
typedef signed char Count;
}
using namespace inner;
} // namespace outer
using namespace outer;

int doubled(long number) {
    ::Count stored = number + 1000;
    long result = 0;
    [](long &result, ::Count stored) {
        result = stored * 2;
    }(result, stored);
    return static_cast<int>(result);
}
} // namespace inventory

int main() { return inventory::doubled(1) == 2002 ? 0 : 1; }
