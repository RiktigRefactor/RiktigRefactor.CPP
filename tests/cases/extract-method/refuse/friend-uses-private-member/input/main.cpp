class Account {
    int balance_ = 40;
    friend int audit(const Account &account);
};

int audit(const Account &account) {
    int doubled = /*[*/account.balance_ * 2/*]*/;
    return doubled + 2;
}

int main() {
    Account account;
    return audit(account) == 82 ? 0 : 1;
}
