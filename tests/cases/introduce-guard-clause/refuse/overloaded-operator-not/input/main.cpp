int hits = 0;

struct Odd {
    bool operator!() const { return false; }
    explicit operator bool() const { return false; }
};

void run(Odd odd) {
    /*|*/if (!odd) {
        hits += 1;
    }
}

int main() {
    run(Odd{});
    return hits == 0 ? 0 : 1;
}
