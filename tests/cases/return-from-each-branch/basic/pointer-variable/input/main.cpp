int first = 1;
int second = 2;

int *choose(bool useFirst) {
    int *chosen = nullptr;
    if (useFirst) {
        chosen = &first;
    } else {
        chosen = &second;
    }
    return /*|*/chosen;
}

int main() {
    return *choose(true) == 1 && *choose(false) == 2 ? 0 : 1;
}
