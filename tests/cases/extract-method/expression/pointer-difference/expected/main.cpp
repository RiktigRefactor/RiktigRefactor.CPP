static auto distanceBetween(int *last, int *first) {
    return last - first;
}

int main() {
    int values[4] = {};
    int *first = values;
    int *last = values + 3;
    auto distance = distanceBetween(last, first);
    return distance == 3 ? 0 : 1;
}
