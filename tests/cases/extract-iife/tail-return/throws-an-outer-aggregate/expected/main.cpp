struct Problem {
    int code;
};

int check(int value) {
    Problem problem{value};
    return [](int &value, Problem &problem) -> int {
        if (value > 0) {
            return value;
        }
        throw problem;
    }(value, problem);
}

int main() {
    try {
        check(-3);
    } catch (Problem problem) {
        return problem.code == -3 && check(2) == 2 ? 0 : 1;
    }
    return 1;
}
