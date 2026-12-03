int hits = 0;

template <typename T>
void run(T value) {
    /*|*/if (value) {
        hits += 1;
    }
}

int main() {
    run(1);
    run(0);
    return hits == 1 ? 0 : 1;
}
