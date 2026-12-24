struct C {
    int *kept;
    int &bound;
    int sum = 0;

    C(int k, int j) : kept(&k), bound(j) {
        [this](int &k, int &j) -> void {
            *kept = 5;
            bound = 7;
            sum = k + j;
            return;
        }(k, j);
    }
};

int main() { return C(1, 2).sum == 12 ? 0 : 1; }
