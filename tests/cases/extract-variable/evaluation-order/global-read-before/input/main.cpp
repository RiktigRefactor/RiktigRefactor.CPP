struct Out {
    int trace = 0;
    Out &operator<<(int digit) {
        trace = trace * 10 + digit;
        return *this;
    }
};

int level = 1;
int raise() { return ++level; }

int main() {
    Out out;
    out << level << /*[*/raise()/*]*/;
    return out.trace == 12 ? 0 : 1;
}
