class Box {
  public:
    int get() { return 1; }
    int get() const { return 2; }
  private:
    int firstValue() const {
        return get() * 10;
    }

  public:
    int read() const {
        int value = firstValue();
        return value;
    }
};

int main() {
    Box box;
    return box.read() == 20 ? 0 : 1;
}
