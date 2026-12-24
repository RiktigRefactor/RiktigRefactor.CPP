using Amount = long;

namespace shop {
using ::Amount;
}

template <class T, int Length>
struct Row {
    T items[Length];
};

int total() {
    constexpr int length = 3;
    Row<shop::Amount, length> row{1, 2, 3};
    bool result = /*[*/row.items[0] + row.items[1] == 3/*]*/;
    return result ? 3 : 0;
}

int main() { return total() == 3 ? 0 : 1; }
