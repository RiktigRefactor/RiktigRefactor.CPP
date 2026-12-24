unsigned seen = 0;

void count() {
    /*|*/for (unsigned i = 1; i <= 1; --i) {
        seen = seen * 10 + i + 1;
    }
}

int main() {
    count();
    return seen == 21 ? 0 : 1;
}
