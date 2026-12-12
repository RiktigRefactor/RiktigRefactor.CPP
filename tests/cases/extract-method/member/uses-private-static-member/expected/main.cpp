class Limits {
  public:
    int room(int value) const;

  private:
    static const int Max = 10;
    static int remaining(int value);
};

int Limits::remaining(int value) {
    return Max - value;
}

int Limits::room(int value) const {
    int result = remaining(value);
    return result;
}

int main() {
    Limits limits;
    return limits.room(4) == 6 ? 0 : 1;
}
