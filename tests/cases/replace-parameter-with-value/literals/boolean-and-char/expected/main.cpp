int pick(int a, int b) {
    bool flag = true;
    return flag ? a : b;
}

int main() {
    return pick(1, 2) + pick(3, 4) == 4 ? 0 : 1;
}
