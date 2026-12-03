int pick(bool a, bool b) {
    int result = 0;
    if (a) {
        result = 1;
    } else if (b) {
        result = 2;
    }
    return /*|*/result;
}

int main() {
    return pick(true, false) == 1 && pick(false, true) == 2 && pick(false, false) == 0 ? 0 : 1;
}
