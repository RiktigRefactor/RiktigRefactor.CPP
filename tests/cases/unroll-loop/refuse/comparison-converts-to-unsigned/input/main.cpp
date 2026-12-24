int runs = 0;

int count() {
    /*|*/for (int i = -1; i < 2u; ++i) {
        ++runs;
    }
    return runs;
}

int main() { return count() == 0 ? 0 : 1; }
