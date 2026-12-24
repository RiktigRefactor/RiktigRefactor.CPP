int numbers[3] = {1, 2, 3};
int others[3] = {4, 5, 6};

int (&choose(bool first))[3] {
    return [](bool first) -> int (&)[3] {
        if (first) {
            return numbers;
        }
        return others;
    }(first);
}

int main() { return choose(true)[2] == 3 && &choose(false) == &others ? 0 : 1; }
