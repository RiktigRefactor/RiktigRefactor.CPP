int which(const int &) { return 1; }
int which(int &&) { return 2; }

int main() {
    int a = 3;
    return which(/*[*/a + 1/*]*/) == 2 ? 0 : 1;
}
