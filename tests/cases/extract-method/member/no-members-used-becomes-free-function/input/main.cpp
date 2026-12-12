struct Meter {
    int reading(int raw) const;
};

int Meter::reading(int raw) const {
    int halved = /*[*/raw / 2/*]*/;
    return halved + 1;
}

int main() {
    Meter meter;
    return meter.reading(10) == 6 ? 0 : 1;
}
