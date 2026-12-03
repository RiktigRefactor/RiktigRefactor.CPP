int global = 3;

int main() {
    int & /*|*/alias = global;
    return alias == 3 ? 0 : 1;
}
