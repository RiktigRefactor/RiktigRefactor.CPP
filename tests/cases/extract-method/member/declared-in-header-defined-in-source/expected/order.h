#pragma once

class Order {
  public:
    Order(int price, int quantity, int discount) : price(price), quantity(quantity), discount(discount) {}
    int total() const;

  private:
    int price;
    int quantity;
    int discount;
    int discounted() const;
};
