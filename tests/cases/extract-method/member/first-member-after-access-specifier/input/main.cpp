class Gauge {
    int level_ = 21;

  public:
    int reading() const {
        return /*[*/level_ * 2/*]*/;
    }
};

int main() {
    Gauge gauge;
    return gauge.reading() == 42 ? 0 : 1;
}
