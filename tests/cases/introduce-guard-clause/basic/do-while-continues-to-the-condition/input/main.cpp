int iterations = 0;
int evens = 0;

void run() {
    int n = 0;
    do {
        n += 1;
        iterations += 1;
        /*|*/if (n % 2 == 0) {
            evens += 1;
        }
    } while (n < 6);
}

int main() {
    run();
    return iterations == 6 && evens == 3 ? 0 : 1;
}
