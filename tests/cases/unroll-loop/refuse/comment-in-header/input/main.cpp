int main() {
    int count = 0;
    /*|*/for (int i = 0; i < 2; ++i) /* twice */ {
        count += 1;
    }
    return count == 2 ? 0 : 1;
}
