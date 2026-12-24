struct Counters {};

struct Shop {
    static int /*|*/visitors();
};

int Shop::visitors() { return 3; }

extern "C" int visitorsForC() __attribute__((alias("_ZN4Shop8visitorsEv")));

int main() { return Shop::visitors() + visitorsForC() == 6 ? 0 : 1; }
