// begin-snippet: extract-method-before
double invoice(double subtotal, double rate) {
    double tax = /*[*/subtotal * rate/*]*/;
    return subtotal + tax;
}
// end-snippet

int main() { return invoice(100.0, 0.25) == 125.0 ? 0 : 1; }
