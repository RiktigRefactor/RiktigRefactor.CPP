int main() {
    auto scale = [](int x) {
        auto twice = x * 2;
        return twice + 1;
    };
    return scale(4) == 9 ? 0 : 1;
}
