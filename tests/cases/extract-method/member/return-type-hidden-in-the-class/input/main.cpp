typedef long long Amount;

struct Account {
    typedef int Amount;
    int fee = 2;
    static ::Amount balance() { return 6000000000LL; }
    long long total(int extra);
};

long long Account::total(int extra) {
    long long sum = /*[*/balance()/*]*/;
    return sum + extra + fee;
}

int main() {
    Account account;
    return account.total(1) == 6000000003LL ? 0 : 1;
}
