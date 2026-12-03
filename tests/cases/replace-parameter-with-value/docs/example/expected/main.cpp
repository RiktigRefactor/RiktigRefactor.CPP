// begin-snippet: replace-parameter-with-value-after
double discounted(double price) {
    double rate = 0.5;
    return price * (1 - rate);
}

double total() {
    return discounted(100) + discounted(30);
}
// end-snippet

int main() {
    return total() == 65 ? 0 : 1;
}
