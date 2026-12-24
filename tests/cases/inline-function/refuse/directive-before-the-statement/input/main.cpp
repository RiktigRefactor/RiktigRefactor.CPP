int last = 0;

int add(int first, int second) { return first + second; }

void store(bool enabled) {
#ifdef OPTIONAL
    if (enabled)
#endif
    last = /*|*/add(1, 2);
}

int main() {
    store(true);
    return last == 3 ? 0 : 1;
}
