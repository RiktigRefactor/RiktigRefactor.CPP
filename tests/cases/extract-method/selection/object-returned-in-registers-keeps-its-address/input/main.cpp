struct Registered;
Registered *last = nullptr;

struct Registered {
    int value = 5;
    Registered() { last = this; }
};

int main() {
    Registered registered = /*[*/Registered()/*]*/;
    return last == &registered ? 0 : 1;
}
