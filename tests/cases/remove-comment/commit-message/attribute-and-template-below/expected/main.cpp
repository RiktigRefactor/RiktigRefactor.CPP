namespace shop {
struct Order {
    template <typename T>
    [[nodiscard]] static T add(T a, T b) {
        return a + b;
    }
};
} // namespace shop

int main() { return shop::Order::add(1, 2) - 3; }
