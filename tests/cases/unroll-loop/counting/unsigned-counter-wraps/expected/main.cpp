unsigned seen = 0;

void count() {
    {
        unsigned i = 1;
        seen = seen * 10 + i + 1;
    }
    {
        unsigned i = 0;
        seen = seen * 10 + i + 1;
    }
}

int main() {
    count();
    return seen == 21 ? 0 : 1;
}
