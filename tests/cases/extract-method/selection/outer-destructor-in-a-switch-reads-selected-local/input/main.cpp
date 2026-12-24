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

void record(int value) {
    switch (value) {
    case 5:
        Guard guard;
        Scribble scribble;
        /*[*/int result = value + 1;
        guard.watched = &result;/*]*/
    }
}

int main() {
    record(5);
    return seen == 6 ? 0 : 1;
}
