struct Counter {
    int count = 1;
    int next() {
        auto read = [*this]() {
            return /*[*/count + 1/*]*/;
        };
        return read();
    }
};

int main() {
    Counter counter;
    return counter.next() == 2 ? 0 : 1;
}
