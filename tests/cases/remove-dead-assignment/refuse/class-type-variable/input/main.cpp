int assignments = 0;

struct Counter {
    int value = 0;
    Counter &operator=(const Counter &) {
        ++assignments;
        return *this;
    }
};

int f() {
    Counter counter;
    Counter other;
    /*|*/counter = other;
    return 1;
}

int main() {
    return f() == 1 && assignments == 1 ? 0 : 1;
}
