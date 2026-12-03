int pick(int n) {
    switch (n) {
    case 1:
        return /*[*/n + 10/*]*/;
    case 2:
        return 20;
    default:
        return 0;
    }
}

int main() {
    return pick(1) == 11 && pick(2) == 20 ? 0 : 1;
}
