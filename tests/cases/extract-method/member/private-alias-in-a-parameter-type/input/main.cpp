class Counter {
    using Count = int;

  public:
    int doubled(int extra) const;
};

int Counter::doubled(int extra) const {
    Count local = extra;
    return /*[*/local * 2/*]*/;
}

int main() {
    Counter counter;
    return counter.doubled(4) == 8 ? 0 : 1;
}
