namespace units {
int perMetre() { return 100; }
} // namespace units

int toCentimetres(int metres) {
    using namespace units;
    int result = /*[*/metres * perMetre()/*]*/;
    return result;
}

int main() { return toCentimetres(2) == 200 ? 0 : 1; }
