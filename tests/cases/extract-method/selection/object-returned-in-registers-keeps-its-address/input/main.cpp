struct Registered;
Registered *last = nullptr;

int remember(Registered *registered) {
    last = registered;
    return 5;
}

struct Registered {
    int value = remember(this);
};

int main() {
    Registered registered = /*[*/Registered()/*]*/;
    return last == &registered ? 0 : 1;
}
