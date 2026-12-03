int hits = 0;

struct Odd {
    bool operator!() const { return true; }
    explicit operator bool() const { return true; }
};

void run(const Odd &odd) {
    /*|*/if (odd) {
        hits += 1;
    }
}

int main() {
    run(Odd{});
    return hits == 1 ? 0 : 1;
}
