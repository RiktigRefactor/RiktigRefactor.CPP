int calls = 0;

int next(int n) {
    return n + 1;
}

int bump() {
    return ++calls;
}

int main() {
    bool never = false;
    bool r = never && /*|*/next(bump()) > 0;
    return calls == 0 && !r ? 0 : 1;
}
