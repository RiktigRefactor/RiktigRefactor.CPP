struct Meter {
    int reading(int raw) const;
};

static int half(int raw) {
    return raw / 2;
}

int Meter::reading(int raw) const {
    int halved = half(raw);
    return halved + 1;
}

int main() {
    Meter meter;
    return meter.reading(10) == 6 ? 0 : 1;
}
