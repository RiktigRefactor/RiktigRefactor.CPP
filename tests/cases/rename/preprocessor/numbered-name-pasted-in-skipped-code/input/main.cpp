#define VISITORS(n) visitors##n

struct Shop {
    int /*|*/visitors2() { return 3; }
};

int main() {
    Shop shop;
#ifdef EXTRA
    shop.VISITORS(2)();
#endif
    return shop.visitors2() == 3 ? 0 : 1;
}
