struct C {
    int *kept;
    int &bound;
    int sum = 0;

private:
    void extracted(int &k, int &j) {
        *kept = 5;
        bound = 7;
        sum = k + j;
        return;
    }

public:
    C(int k, int j) : kept(&k), bound(j) {
        extracted(k, j);
    }
};

int main() { return C(1, 2).sum == 12 ? 0 : 1; }
