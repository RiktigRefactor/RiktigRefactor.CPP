#include <string_view>

struct Counters {
  public:
    static std::string_view where() { return __func__; }
};

struct Shop {
};

int main() { return Counters::where() == "where" ? 0 : 1; }
