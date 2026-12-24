[[noreturn]] void fail(int code) { throw code; }

int pick(int kind) {
    int seen = 0;
    return [](int kind, int &seen) -> int {
        switch (kind) {
        case 0:
            return 10;
        case 1:
            throw 11;
        case 2:
            fail(12);
        case 3:
            try {
                fail(1);
            } catch (int code) {
                return 13 * code;
            }
        default:
            break;
        }
        while (true) {
            if (++seen == kind) {
                return seen;
            }
        }
    }(kind, seen);
}

int caught(int kind) {
    try {
        return pick(kind);
    } catch (int code) {
        return -code;
    }
}

int main() {
    return caught(0) == 10 && caught(1) == -11 && caught(2) == -12 && caught(3) == 13 && caught(4) == 4 ? 0 : 1;
}
