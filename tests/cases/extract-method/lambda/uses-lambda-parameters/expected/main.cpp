static constexpr int weighted(int points, int weight) {
    return points * weight + 1;
}

int main() {
    auto score = [](int points, int weight) {
        int result = weighted(points, weight);
        return result;
    };
    constexpr int fixed = score(2, 3);
    static_assert(fixed == 7);
    return score(4, 5) == 21 ? 0 : 1;
}
