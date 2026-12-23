struct C {
    int *kept;
    int &bound;
    int sum = 0;

    C(int k, int j) : kept(&k), bound(j) {
        /*[*/*kept = 5;
        bound = 7;
        sum = k + j;
        return;/*]*/
    }
};

int main() { return C(1, 2).sum == 12 ? 0 : 1; }
