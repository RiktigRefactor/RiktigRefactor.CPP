int next() {
    /*|*/for (int i = 0; i < 2; ++i) {
        static int counter = 0;
        ++counter;
        if (i == 1) {
            return counter;
        }
    }
    return -1;
}

int main() {
    next();
    return next() == 4 ? 0 : 1;
}
