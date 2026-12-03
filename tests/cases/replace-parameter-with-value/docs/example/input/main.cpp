// begin-snippet: replace-parameter-with-value-before
double discounted(double price, double /*|*/rate) {
    return price * (1 - rate);
}

double total() {
    return discounted(100, 0.5) + discounted(30, 0.5);
}
// end-snippet

int main() {
    return total() == 65 ? 0 : 1;
}
