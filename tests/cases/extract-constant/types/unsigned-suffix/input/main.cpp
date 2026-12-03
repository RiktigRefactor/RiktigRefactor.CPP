unsigned masked(unsigned value) {
    return value & /*[*/0xFFu/*]*/;
}

int main() {
    return masked(0x1234u) == 0x34u ? 0 : 1;
}
