template <typename T>
T sum() {
    T total = 0;
    /*|*/for (int i = 0; i < 3; ++i) {
        total += 1;
    }
    return total;
}

int main() {
    return sum<int>() == 3 ? 0 : 1;
}
