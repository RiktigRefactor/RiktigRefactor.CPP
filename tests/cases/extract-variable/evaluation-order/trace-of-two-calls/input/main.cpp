int trace = 0;

struct Out {
    Out &operator<<(int) { return *this; }
};

int first() {
    trace = trace * 10 + 1;
    return 1;
}

int second() {
    trace = trace * 10 + 2;
    return 2;
}

int main() {
    Out out;
    out << first() << /*[*/second()/*]*/;
    return trace == 12 ? 0 : 1;
}
