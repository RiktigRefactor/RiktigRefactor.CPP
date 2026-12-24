int moves = 0;

struct Tracked {
    int value;
    explicit Tracked(int number) : value(number) {}
    Tracked(Tracked &&other) noexcept : value(other.value) {
        other.value = 0;
        ++moves;
    }
    ~Tracked() { value = 0; }
};

Tracked make(int number) {
    if (number < 0) {
        return Tracked(-1);
    }
    /*[*/Tracked result(number);
    return result;/*]*/
}

int main() { return make(4).value == 4 && moves == 1 ? 0 : 1; }
