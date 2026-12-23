int seen = 0;

struct Guard {
    int *watched = nullptr;
    ~Guard() { seen = *watched; }
};

struct Scribble {
    ~Scribble() {
        volatile int noise[64];
        for (int index = 0; index < 64; ++index) {
            noise[index] = 77;
        }
    }
};

int compute(int value) {
    Guard guard;
    Scribble scribble;
    /*[*/int result = value + 1;
    guard.watched = &result;
    return result;/*]*/
}

int main() { return compute(5) == 6 && seen == 6 ? 0 : 1; }
