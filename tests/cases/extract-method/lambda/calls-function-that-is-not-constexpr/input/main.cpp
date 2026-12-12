int logged = 0;

void log(int value) { logged += value; }

int main() {
    auto report = [](int value) {
        /*[*/log(value);
        log(value);/*]*/
    };
    report(21);
    return logged == 42 ? 0 : 1;
}
