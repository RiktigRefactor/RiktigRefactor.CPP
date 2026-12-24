class Machine {
    struct State {
        int number;
    };
    static State start(bool warm);

  public:
    static int first(bool warm) { return start(warm).number; }
  private:
    static Machine::State extracted(bool warm, int &base);
};

Machine::State Machine::extracted(bool warm, int &base) {
    if (warm) {
        return {base};
    }
    return {base + 1};
}

Machine::State Machine::start(bool warm) {
    int base = 4;
    return extracted(warm, base);
}

int main() { return Machine::first(true) == 4 && Machine::first(false) == 5 ? 0 : 1; }
