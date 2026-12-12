class Limits {
  public:
    int clamp(int value) const;

  private:
    static const int Max = 10;
};

int Limits::clamp(int value) const {
    int result = /*[*/value > Max ? Max : value/*]*/;
    return result;
}

int main() {
    Limits limits;
    return limits.clamp(25) == 10 && limits.clamp(5) == 5 ? 0 : 1;
}
