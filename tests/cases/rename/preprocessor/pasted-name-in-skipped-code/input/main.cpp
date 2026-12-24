#define PASTE(a, b) a##b

struct Shop {
    int /*|*/visitors() { return 3; }
};

int main() {
    Shop shop;
#ifdef EXTRA
    shop.PASTE(visi, tors)();
#endif
    return shop.visitors() == 3 ? 0 : 1;
}
