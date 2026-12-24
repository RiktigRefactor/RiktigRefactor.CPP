#define PASTE(a, b) a##b

struct Shop {
    int /*|*/visitors() { return 3; }
    int closing() { return 5; }
};

int main() {
    Shop shop;
#ifdef EXTRA
    shop.PASTE(clo, sing)();
#endif
    return shop.visitors() == 3 ? 0 : 1;
}
