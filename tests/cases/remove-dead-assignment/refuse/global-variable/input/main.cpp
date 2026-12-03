int level = 0;

void raise() {
    /*|*/level = 5;
}

int main() {
    raise();
    return level == 5 ? 0 : 1;
}
