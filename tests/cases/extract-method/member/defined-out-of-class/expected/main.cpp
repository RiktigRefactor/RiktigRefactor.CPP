class Order {
  public:
    Order(double price, int qty) : price_(price), qty_(qty) {}
    double total(double discount) const;

  private:
    double price_;
    int qty_;
    double discounted(double discount) const;
};

double Order::discounted(double discount) const {
    return price_ * qty_ * (1 - discount);
}

double Order::total(double discount) const {
    double amount = discounted(discount);
    return amount;
}

int main() {
    const Order order(10.0, 3);
    return order.total(0.5) == 15.0 ? 0 : 1;
}
