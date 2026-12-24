struct Text {
    operator int() const { throw 1; }
};

double parse(bool isText) {
    int fallback = 7;
    /*[*/try {
        if (isText) {
            return Text{};
        }
        return 1;
    } catch (int) {
        return fallback / 2;
    }/*]*/
}

int main() { return parse(true) == 3.0 && parse(false) / 2 == 0.5 ? 0 : 1; }
