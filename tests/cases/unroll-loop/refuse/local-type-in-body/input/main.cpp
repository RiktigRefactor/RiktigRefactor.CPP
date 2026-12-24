template <class Tag> int calls(Tag) {
    static int count = 0;
    return ++count;
}

int main() {
    int last = 0;
    /*|*/for (int i = 0; i < 3; ++i) {
        struct Tag {};
        last = calls(Tag{});
    }
    return last == 3 ? 0 : 1;
}
