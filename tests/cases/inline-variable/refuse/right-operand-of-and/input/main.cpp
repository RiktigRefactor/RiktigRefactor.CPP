int checks = 0;

bool check() {
    ++checks;
    return true;
}

int main() {
    bool enabled = false;
    bool /*|*/ok = check();
    return (enabled && ok) == false && checks == 1 ? 0 : 1;
}
