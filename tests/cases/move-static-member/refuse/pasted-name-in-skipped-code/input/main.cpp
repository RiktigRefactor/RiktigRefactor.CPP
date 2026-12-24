#define PASTE(a, b) a##b

struct Counters {};

struct Shop {
    static int /*|*/visitors() { return 3; }
};

int main() {
#ifdef EXTRA
    Shop::PASTE(visi, tors)();
#endif
    return Shop::visitors() == 3 ? 0 : 1;
}
