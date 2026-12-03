int total = 0;

int bump() {
    return ++total;
}

int main() {
    total += /*[*/bump()/*]*/;
    return total == 2 ? 0 : 1;
}
