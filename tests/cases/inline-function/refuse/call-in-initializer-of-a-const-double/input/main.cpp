double seven() { return 3.0 + 4.0; }

int main() {
    const double length = /*|*/seven();
    char buffer[(int)length];
    return __builtin_object_size(buffer, 0) == static_cast<decltype(sizeof(0))>(-1) ? 0 : 1;
}
