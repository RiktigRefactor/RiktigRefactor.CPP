class Account {
  public:
    int cents = 250;
    int dollars() const {
        return /*[*/cents / 100/*]*/;
    }
};

int main() {
    Account account;
    return account.dollars() == 2 ? 0 : 1;
}
