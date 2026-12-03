int shadowed(int limit) {
    int /*|*/cap = limit;
    int total = 0;
    {
        int limit = 100;
        total += cap + limit * 0;
    }
    return total;
}

int main() {
    return shadowed(5) == 5 ? 0 : 1;
}
