int runs = 0;

void count(bool enabled) {
#ifdef OPTIONAL
    if (enabled)
#endif
    /*|*/for (int i = 0; i < 2; ++i) {
        ++runs;
    }
}

int main() {
    count(true);
    return runs == 2 ? 0 : 1;
}
