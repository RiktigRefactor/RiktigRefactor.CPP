namespace units {
int perMetre() { return 100; }
} // namespace units

int toCentimetres(int metres) {
    /*[*/using namespace units;/*]*/
    return metres * perMetre();
}

int main() {
    return toCentimetres(2) == 200 ? 0 : 1;
}
