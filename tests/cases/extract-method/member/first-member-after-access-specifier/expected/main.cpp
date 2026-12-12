class Gauge {
    int level_ = 21;

    int doubled() const {
        return level_ * 2;
    }

  public:
    int reading() const {
        return doubled();
    }
};

int main() {
    Gauge gauge;
    return gauge.reading() == 42 ? 0 : 1;
}
