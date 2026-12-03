int counter() {
    static int base = /*[*/2 + 3/*]*/;
    return base++;
}

int main() {
    counter();
    return counter() == 6 ? 0 : 1;
}
