int first = 1;
int second = 2;

int *choose(bool useFirst) {
    int *chosen = nullptr;
    if (useFirst) {
        return &first;
    } else {
        return &second;
    }
}

int main() {
    return *choose(true) == 1 && *choose(false) == 2 ? 0 : 1;
}
