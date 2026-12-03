int capped(int limit) {
    return limit > 0 ? /*[*/100/*]*/ : 0;
}

int main() {
    return capped(1) == 100 ? 0 : 1;
}
