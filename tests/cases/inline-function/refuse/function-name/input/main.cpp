unsigned long name_size(int n) {
    return sizeof(__func__);
}

int main() {
    unsigned long r = /*|*/name_size(1);
    return r == sizeof("name_size") ? 0 : 1;
}
