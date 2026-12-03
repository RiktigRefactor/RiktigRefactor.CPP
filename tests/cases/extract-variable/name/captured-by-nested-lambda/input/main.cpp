int scale = 10;

int main() {
    int a = 2;
    int product = /*[*/a * 3/*]*/;
    auto apply = [=] { return scale; };
    return product + apply() == 16 ? 0 : 1;
}
