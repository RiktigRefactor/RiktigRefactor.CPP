int note(const int& value) {
    return value;
}

int call() {
    return note(/*[*/5/*]*/);
}

int main() {
    return call() == 5 ? 0 : 1;
}
