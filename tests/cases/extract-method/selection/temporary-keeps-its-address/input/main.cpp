struct Registered;
Registered *last = nullptr;

struct Registered {
    int value = 5;
    Registered() { last = this; }
    int get() const { return value; }
};

int overwrite(int value) {
    volatile int scratch[64];
    for (int index = 0; index < 64; ++index) {
        scratch[index] = value;
    }
    return scratch[0];
}

int main() {
    int seen = (/*[*/Registered().get()/*]*/, overwrite(9), last->value);
    return seen == 5 ? 0 : 1;
}
