long long withSmallConstant();
long long withLargeConstant();

int main() { return withSmallConstant() == 5 && withLargeConstant() == 6000000003LL ? 0 : 1; }
