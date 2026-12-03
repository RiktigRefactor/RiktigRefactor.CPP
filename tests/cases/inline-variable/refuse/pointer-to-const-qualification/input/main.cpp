int main() {
    int value = 4;
    const int * /*|*/view = &value;
    return *view == 4 ? 0 : 1;
}
