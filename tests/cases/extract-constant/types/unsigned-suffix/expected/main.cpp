constexpr unsigned int mask = 0xFFu;

unsigned masked(unsigned value) {
    return value & mask;
}

int main() {
    return masked(0x1234u) == 0x34u ? 0 : 1;
}
