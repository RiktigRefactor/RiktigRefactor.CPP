struct Registered;
Registered *last = nullptr;
int seen = 0;

struct Registered {
    int value;
    explicit Registered(int number) : value(number) { last = this; }
};

struct Guard {
    ~Guard() { seen = last->value; }
};

struct Scribble {
    ~Scribble() {
        volatile int noise[64];
        for (int index = 0; index < 64; ++index) {
            noise[index] = 77;
        }
    }
};

Registered make(int value) {
    Guard guard;
    Scribble scribble;
    /*[*/return Registered(value);/*]*/
}

int main() { return make(5).value == 5 && seen == 5 ? 0 : 1; }
