int pick(int n) {
    auto remainder = n % 3;
    switch (remainder) {
    case 0:
        return 10;
    case 1:
        return 20;
    default:
        return 30;
    }
}

int main() {
    return pick(6) == 10 && pick(7) == 20 && pick(8) == 30 ? 0 : 1;
}
