namespace app {

constexpr int scale = 10;

int scaled(int value) {
    auto times = [](int x) { return x * scale; };
    return times(value);
}

}

int main() {
    return app::scaled(4) == 40 ? 0 : 1;
}
