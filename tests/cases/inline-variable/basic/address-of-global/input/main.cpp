int slot = 0;

void fill() {
    int *cell = &slot;
    *cell = 5;
}

int main() {
    int * /*|*/target = &slot;
    *target = 7;
    fill();
    return slot == 5 ? 0 : 1;
}
