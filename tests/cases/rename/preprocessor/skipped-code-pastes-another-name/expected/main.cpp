#define PASTE(a, b) a##b

struct Shop {
    int guests() { return 3; }
    int closing() { return 5; }
};

int main() {
    Shop shop;
#ifdef EXTRA
    shop.PASTE(clo, sing)();
#endif
    return shop.guests() == 3 ? 0 : 1;
}
