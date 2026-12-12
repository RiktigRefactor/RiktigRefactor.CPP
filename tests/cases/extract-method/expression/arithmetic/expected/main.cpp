// begin-snippet: extract-method-after
static double computeTax(double subtotal, double rate) {
    return subtotal * rate;
}

double invoice(double subtotal, double rate) {
    double tax = computeTax(subtotal, rate);
    return subtotal + tax;
}
// end-snippet

int main() { return invoice(100.0, 0.25) == 125.0 ? 0 : 1; }
