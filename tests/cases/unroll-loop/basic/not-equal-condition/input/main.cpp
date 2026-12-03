int main() {
    int count = 0;
    /*|*/for (long i = 0; i != 4; i += 2) {
        count += static_cast<int>(i) + 1;
    }
    return count == 4 ? 0 : 1;
}
