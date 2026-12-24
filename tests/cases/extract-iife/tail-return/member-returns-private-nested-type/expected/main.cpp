class Machine {
    struct State {
        int number;
    };
    static State start(bool warm);

  public:
    static int first(bool warm) { return start(warm).number; }
};

Machine::State Machine::start(bool warm) {
    int base = 4;
    return [](bool warm, int &base) -> Machine::State {
        if (warm) {
            return {base};
        }
        return {base + 1};
    }(warm, base);
}

int main() { return Machine::first(true) == 4 && Machine::first(false) == 5 ? 0 : 1; }
