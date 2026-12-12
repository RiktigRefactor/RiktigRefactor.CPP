struct Settings {
    int retries = /*[*/1 + 2/*]*/;
};

int main() {
    Settings settings;
    return settings.retries == 3 ? 0 : 1;
}
