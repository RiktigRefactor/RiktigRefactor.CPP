int f() {
    int target = 5;
    int *cursor = &target;
    /*|*/cursor = nullptr;
    return target;
}

int main() {
    return f() == 5 ? 0 : 1;
}
