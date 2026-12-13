#include <utility>
#include <vector>

#define MOVE(x) mo##ve(x)

class Buffer {
  public:
    int base = 0;
    bool drain() {
        std::vector<int> values(3);
        auto taken = MOVE(values);
        return values.empty() && taken.size() == 3;
    }
    int count(std::vector<int> &values) {
        return /*[*/base + static_cast<int>(values.size())/*]*/;
    }
};

int main() {
    Buffer buffer;
    std::vector<int> values(1);
    return buffer.drain() && buffer.count(values) == 1 ? 0 : 1;
}
