#pragma once

class Length {
  public:
    explicit Length(int millimetres) : millimetres_(millimetres) {}
    int in(int unit) const;

  private:
    int millimetres_;
};

inline int Length::in(int unit) const {
    int value = /*[*/millimetres_ / unit/*]*/;
    return value;
}
