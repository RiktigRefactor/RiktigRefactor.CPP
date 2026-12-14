class Counter {
    using Count = int;

  public:
    int doubled(int extra) const;
};

static int twice(int local) {
    return local * 2;
}

int Counter::doubled(int extra) const {
    Count local = extra;
    return twice(local);
}

int main() {
    Counter counter;
    return counter.doubled(4) == 8 ? 0 : 1;
}
