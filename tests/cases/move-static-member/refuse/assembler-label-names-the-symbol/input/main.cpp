struct Counters {};

struct Shop {
    static int /*|*/visitors() { return 3; }
};

extern "C" int visitorsForC() __asm__("_ZN4Shop8visitorsEv");

int main() { return Shop::visitors() == 3 ? 0 : 1; }
