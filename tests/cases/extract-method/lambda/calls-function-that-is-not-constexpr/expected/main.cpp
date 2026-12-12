int logged = 0;

void log(int value) { logged += value; }

static void logTwice(int value) {
    log(value);
    log(value);
}

int main() {
    auto report = [](int value) {
        logTwice(value);
    };
    report(21);
    return logged == 42 ? 0 : 1;
}
