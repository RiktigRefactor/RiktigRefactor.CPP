struct Registered;
Registered *last = nullptr;

struct Registered {
    int value = 5;
    Registered() { last = this; }
};

int overwrite(int value) {
    volatile int scratch[64];
    for (int index = 0; index < 64; ++index) {
        scratch[index] = value;
    }
    return scratch[0];
}

int main() {
    {
        /*[*/Registered registered;/*]*/
        overwrite(9);
        if (last->value != 5) {
            return 1;
        }
    }
    return 0;
}
