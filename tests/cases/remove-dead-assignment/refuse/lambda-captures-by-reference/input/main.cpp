int f() {
    int x = 1;
    auto read = [&] { return x; };
    /*|*/x = 5;
    return read();
}

int main() {
    return f() == 5 ? 0 : 1;
}
