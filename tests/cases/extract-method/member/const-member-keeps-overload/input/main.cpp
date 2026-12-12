class Box {
  public:
    int get() { return 1; }
    int get() const { return 2; }
    int read() const {
        int value = /*[*/get() * 10/*]*/;
        return value;
    }
};

int main() {
    Box box;
    return box.read() == 20 ? 0 : 1;
}
