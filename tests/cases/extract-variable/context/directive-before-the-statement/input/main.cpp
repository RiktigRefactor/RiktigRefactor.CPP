int last = 0;

void store(int first, int second, bool enabled) {
#ifdef OPTIONAL
    if (enabled)
#endif
    last = /*[*/first + second/*]*/;
}

int main() {
    store(1, 2, true);
    return last == 3 ? 0 : 1;
}
