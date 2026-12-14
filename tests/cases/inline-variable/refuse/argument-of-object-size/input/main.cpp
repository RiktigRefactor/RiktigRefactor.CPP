int main() {
    char buffer[10];
    char */*|*/third = buffer + 2;
    long left = (long)__builtin_object_size(third, 0);
    return left == -1 ? 0 : 1;
}
