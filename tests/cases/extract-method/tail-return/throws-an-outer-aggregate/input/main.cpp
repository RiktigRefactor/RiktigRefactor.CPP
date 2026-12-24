struct Problem {
    int code;
};

int check(int value) {
    Problem problem{value};
    /*[*/if (value > 0) {
        return value;
    }
    throw problem;/*]*/
}

int main() {
    try {
        check(-3);
    } catch (Problem problem) {
        return problem.code == -3 && check(2) == 2 ? 0 : 1;
    }
    return 1;
}
