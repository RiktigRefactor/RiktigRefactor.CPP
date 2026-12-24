struct Celsius {
    int degrees;
    constexpr operator int() const { return degrees; }
};

struct Limits {};

struct Oven {
    static constexpr int /*|*/hottest = Celsius{240};
};

int main() { return Oven::hottest == 240 ? 0 : 1; }
