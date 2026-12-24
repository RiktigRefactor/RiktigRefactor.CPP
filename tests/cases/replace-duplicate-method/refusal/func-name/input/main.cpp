int /*keep:|*/nameLengthA() {
    const char *name = __func__;
    int n = 0;
    while (name[n] != 0) {
        ++n;
    }
    return n;
}

int /*|*/nameLengthBeta() {
    const char *name = __func__;
    int n = 0;
    while (name[n] != 0) {
        ++n;
    }
    return n;
}

int main() {
    return nameLengthBeta() == 14 && nameLengthA() == 11 ? 0 : 1;
}
