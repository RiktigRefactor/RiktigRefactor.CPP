const int *kept = nullptr;

void keep(const int &value) { kept = &value; }

int overwrite(int value) {
    volatile int scratch[64];
    for (int index = 0; index < 64; ++index) {
        scratch[index] = value;
    }
    return scratch[0];
}

int main() {
    int count = 4;
    int seen = (/*[*/keep(count + 1)/*]*/, overwrite(9), *kept);
    return seen == 5 ? 0 : 1;
}
