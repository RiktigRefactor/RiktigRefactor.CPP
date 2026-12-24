int kind(int) { return 1; }
int kind(unsigned) { return 2; }

int sum = 0;

void count() {
    /*|*/for (auto i = 0u; i < 2; ++i) {
        sum += kind(i);
    }
}

int main() {
    count();
    return sum == 4 ? 0 : 1;
}
