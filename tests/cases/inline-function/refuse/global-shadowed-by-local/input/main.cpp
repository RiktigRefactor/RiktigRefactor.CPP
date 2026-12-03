int limit = 100;

bool under(int n) {
    return n < limit;
}

int main() {
    int limit = 1;
    int r = /*|*/under(50);
    return r == 1 ? 0 : 1;
}
