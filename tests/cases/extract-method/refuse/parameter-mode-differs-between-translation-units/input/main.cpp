int ignoredTotal();
int incrementedTotal();

int main() { return ignoredTotal() == 1 && incrementedTotal() == 2 ? 0 : 1; }
