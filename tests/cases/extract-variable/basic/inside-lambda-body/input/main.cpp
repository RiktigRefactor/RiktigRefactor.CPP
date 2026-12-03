int main() {
    auto scale = [](int x) {
        return /*[*/x * 2/*]*/ + 1;
    };
    return scale(4) == 9 ? 0 : 1;
}
