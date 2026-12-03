int main() {
    int value = 50;
    int /*|*/cap = 10;
    int &chosen = value > cap ? cap : value;
    return chosen == 10 ? 0 : 1;
}
