constexpr int pick(bool chosen) {
    int value;
    if (chosen) {
        value = 1;
    }
    return /*[*/chosen ? value : 0/*]*/;
}

int main() {
    constexpr int unchosen = pick(false);
    return unchosen == 0 && pick(true) == 1 ? 0 : 1;
}
