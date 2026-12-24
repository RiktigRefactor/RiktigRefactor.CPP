#define PASTE(a, b) a##b

struct Shop {
    int guests = 3;
    int /*|*/visitors() { return guests; }
};

int main() {
    Shop shop;
#ifdef EXTRA
    shop.PASTE(visi, tors)();
#endif
    return shop.visitors() == 3 ? 0 : 1;
}
