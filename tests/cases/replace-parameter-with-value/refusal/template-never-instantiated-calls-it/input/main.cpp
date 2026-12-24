int discounted(int total, double /*|*/rate) { return static_cast<int>(total * rate); }

template <class T>
int halved(T total) {
    return discounted(total, 0.5);
}

int main() { return discounted(10, 0.5) == 5 ? 0 : 1; }
