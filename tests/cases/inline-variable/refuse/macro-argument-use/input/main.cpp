#define DOUBLE(value) ((value) * 2)

int main() {
    const int /*|*/n = 4;
    return DOUBLE(n) == 8 ? 0 : 1;
}
