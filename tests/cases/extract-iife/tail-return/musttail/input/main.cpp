int add(int left, int right) { return left + right; }

int start(int left, int right) {
    /*[*/++left;
    [[clang::musttail]] return add(left, right);/*]*/
}

int main() { return start(1, 2) == 4 ? 0 : 1; }
