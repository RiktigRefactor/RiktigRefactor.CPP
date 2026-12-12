struct Counter {
    int count = 1;
    decltype(auto) current() { return /*[*/count/*]*/; }
};

int main() {
    Counter counter;
    auto &&seen = counter.current();
    counter.count = 2;
    return seen == 1 ? 0 : 1;
}
