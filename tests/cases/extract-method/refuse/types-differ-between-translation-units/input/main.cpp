long long narrowTotal();
long long wideTotal();

int main() { return narrowTotal() == 5000 && wideTotal() == 5000000000000LL ? 0 : 1; }
