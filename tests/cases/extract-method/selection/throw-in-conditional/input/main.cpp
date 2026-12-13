int pick(bool ok, int value) {
    return ok ? value : /*[*/throw value/*]*/;
}

int main() {
    try {
        pick(false, 1);
    } catch (int) {
        return pick(true, 0);
    }
    return 1;
}
