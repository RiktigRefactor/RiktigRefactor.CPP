struct Text {
    operator int() const { throw 1; }
};

static double extracted(bool isText, int fallback) {
    try {
        if (isText) {
            return Text{};
        }
        return 1;
    } catch (int) {
        return fallback / 2;
    }
}

double parse(bool isText) {
    int fallback = 7;
    return extracted(isText, fallback);
}

int main() { return parse(true) == 3.0 && parse(false) / 2 == 0.5 ? 0 : 1; }
