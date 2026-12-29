namespace shop {
int one() { return 1; }

int two() { return 2; }
} // namespace shop

int main() { return shop::one() + shop::two() - 3; }
