int discounted(int total, double /*|*/rate) { return static_cast<int>(total * rate); }

template <class T>
concept Discountable = requires(T t) { discounted(t, 0.5); };

template <class T>
bool isDiscountable() {
    if constexpr (Discountable<T>) {
        return true;
    } else {
        return false;
    }
}

int main() { return discounted(10, 0.5) == 5 && isDiscountable<int>() ? 0 : 1; }
