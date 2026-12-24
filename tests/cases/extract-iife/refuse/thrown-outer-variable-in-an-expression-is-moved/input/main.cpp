int copies = 0;

struct Problem {
    int code = 3;
    Problem() = default;
    Problem(const Problem &other) : code(other.code) { ++copies; }
    Problem(Problem &&other) noexcept : code(other.code) {}
};

int check(bool fine) {
    Problem problem;
    if (!fine) {
        /*[*/throw problem/*]*/;
    }
    return problem.code;
}

int main() {
    try {
        check(false);
    } catch (Problem &problem) {
        return problem.code == 3 && copies == 0 ? 0 : 1;
    }
    return 1;
}
