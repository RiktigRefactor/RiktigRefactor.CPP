int numbers[3] = {1, 2, 3};
int others[3] = {4, 5, 6};

static auto extracted(bool first) -> int (&)[3] {
    if (first) {
        return numbers;
    }
    return others;
}

int (&choose(bool first))[3] {
    return extracted(first);
}

int main() { return choose(true)[2] == 3 && &choose(false) == &others ? 0 : 1; }
