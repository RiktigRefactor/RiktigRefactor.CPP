int calls = 0;

int touch() {
    return ++calls;
}

int plus_one(int n) {
    return n + 1;
}

int main() {
    bool take = false;
    int r = take ? /*|*/plus_one(touch()) : 0;
    return calls == 0 && r == 0 ? 0 : 1;
}
