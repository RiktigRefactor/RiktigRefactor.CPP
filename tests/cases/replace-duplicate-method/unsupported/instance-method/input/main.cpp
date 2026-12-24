struct Counter {
    int value = 2;
    int /*keep:|*/get() const { return value; }
    int /*|*/read() const { return value; }
};

int main() {
    Counter c;
    return c.read() == 2 && c.get() == 2 ? 0 : 1;
}
