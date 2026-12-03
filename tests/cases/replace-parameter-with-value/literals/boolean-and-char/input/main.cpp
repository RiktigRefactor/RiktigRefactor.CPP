int pick(bool /*|*/flag, int a, int b) {
    return flag ? a : b;
}

int main() {
    return pick(true, 1, 2) + pick(true, 3, 4) == 4 ? 0 : 1;
}
