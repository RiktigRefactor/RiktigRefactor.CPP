int trace = 0;

struct Guard {
    ~Guard() { trace = trace * 10 + 1; }
    int value() const { return 1; }
};

int main() {
    int /*|*/n = Guard().value();
    return n + trace == 2 ? 0 : 1;
}
