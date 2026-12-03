int f() {
    int counter = 0;
    int x = 0;
    /*|*/x = counter++;
    return counter;
}

int main() {
    return f() == 1 ? 0 : 1;
}
