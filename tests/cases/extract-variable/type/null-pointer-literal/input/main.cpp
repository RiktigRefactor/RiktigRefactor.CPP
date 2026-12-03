int which(int *) { return 1; }
int which(...) { return 2; }

int main() {
    return which(/*[*/0/*]*/) == 1 ? 0 : 1;
}
