consteval int squared(int value) { return value * value; }

static consteval int extracted(int side) {
    return squared(side) + 1;
}

int main() {
    constexpr int area = [](int side) { return extracted(side); }(3);
    return area == 10 ? 0 : 1;
}
