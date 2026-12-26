typedef long Count;

namespace inventory {
namespace parts {
namespace {
typedef signed char Count;
}
} // namespace parts
using namespace parts;

int doubled(long number) {
    ::Count stored = number + 1000;
    long result = 0;
    /*[*/result = stored * 2;/*]*/
    return static_cast<int>(result);
}
} // namespace inventory

int main() { return inventory::doubled(1) == 2002 ? 0 : 1; }
