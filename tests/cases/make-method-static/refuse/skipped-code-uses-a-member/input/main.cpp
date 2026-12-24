struct Shop {
    int guests = 3;
    int extra = 2;
    int /*|*/visitors() {
#ifdef EXTRA
        return guests + extra;
#endif
        return guests;
    }
};

int main() {
    Shop shop;
    return shop.visitors() == 3 ? 0 : 1;
}
