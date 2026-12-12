int main() {
    auto score = [](int points, int weight) {
        int result = /*[*/points * weight + 1/*]*/;
        return result;
    };
    constexpr int fixed = score(2, 3);
    static_assert(fixed == 7);
    return score(4, 5) == 21 ? 0 : 1;
}
