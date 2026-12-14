int main() {
    char buffer[10];
    long left = (long)__builtin_object_size(/*[*/buffer + 2/*]*/, 0);
    return left == 8 ? 0 : 1;
}
