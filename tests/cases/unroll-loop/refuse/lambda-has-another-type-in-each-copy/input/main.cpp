template <class Function> int calls(Function) {
    static int count = 0;
    return ++count;
}

int main() {
    int last = 0;
    /*|*/for (int i = 0; i < 3; ++i) {
        last = calls([] {});
    }
    return last == 3 ? 0 : 1;
}
