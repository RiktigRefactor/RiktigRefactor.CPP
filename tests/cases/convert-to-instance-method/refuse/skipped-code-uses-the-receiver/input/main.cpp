struct Shop {
    int guests = 3;
    static int /*|*/visitors(const Shop &shop) {
#ifdef EXTRA
        return shop.guests + 1;
#endif
        return shop.guests;
    }
};

int main() {
    Shop shop;
    return Shop::visitors(shop) == 3 ? 0 : 1;
}
