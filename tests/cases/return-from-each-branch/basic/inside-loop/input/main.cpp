int firstBig(const int *values, int count) {
    for (int i = 0; i < count; ++i) {
        int found = -1;
        if (values[i] > 10) {
            found = values[i];
        } else {
            found = -1;
        }
        return /*|*/found;
    }
    return -2;
}

int main() {
    int values[] = {50, 1};
    return firstBig(values, 2) == 50 && firstBig(values + 1, 1) == -1 && firstBig(values, 0) == -2 ? 0 : 1;
}
