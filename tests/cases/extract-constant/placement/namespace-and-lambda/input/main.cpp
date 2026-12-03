namespace app {

int scaled(int value) {
    auto times = [](int x) { return x * /*[*/10/*]*/; };
    return times(value);
}

}

int main() {
    return app::scaled(4) == 40 ? 0 : 1;
}
