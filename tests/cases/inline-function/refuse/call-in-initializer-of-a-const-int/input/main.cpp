int five() { return 5; }

int main() {
    const int count = /*|*/five();
    char buffer[count];
    return __builtin_object_size(buffer, 0) == (unsigned long)-1 ? 0 : 1;
}
