class Limits {
  public:
    int room(int value) const;

  private:
    static const int Max = 10;
};

int Limits::room(int value) const {
    int result = /*[*/Max - value/*]*/;
    return result;
}

int main() {
    Limits limits;
    return limits.room(4) == 6 ? 0 : 1;
}
