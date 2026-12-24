struct Problem {
    int code;
};

static int extracted(int &value, Problem &problem) {
    if (value > 0) {
        return value;
    }
    throw problem;
}

int check(int value) {
    Problem problem{value};
    return extracted(value, problem);
}

int main() {
    try {
        check(-3);
    } catch (Problem problem) {
        return problem.code == -3 && check(2) == 2 ? 0 : 1;
    }
    return 1;
}
