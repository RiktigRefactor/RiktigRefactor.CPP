#pragma once

class Length {
  public:
    explicit Length(int millimetres) : millimetres_(millimetres) {}
    int in(int unit) const;

  private:
    int millimetres_;
    int scaled(int unit) const;
};

inline int Length::scaled(int unit) const {
    return millimetres_ / unit;
}

inline int Length::in(int unit) const {
    int value = scaled(unit);
    return value;
}
