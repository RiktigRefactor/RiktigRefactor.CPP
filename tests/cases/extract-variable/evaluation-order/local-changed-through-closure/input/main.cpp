struct Out {
    int trace = 0;
    Out &operator<<(int digit) {
        trace = trace * 10 + digit;
        return *this;
    }
};

int main() {
    int level = 1;
    auto raise = [&level] { return ++level; };
    Out out;
    out << level << /*[*/raise()/*]*/;
    return out.trace == 12 ? 0 : 1;
}
