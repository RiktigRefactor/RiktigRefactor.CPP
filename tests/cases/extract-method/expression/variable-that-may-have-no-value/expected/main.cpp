int seen = 0;
int skipped = 0;

static void addToSeen(bool present, int &value) {
    if (present) {
        seen += value;
    }
}

void show(bool present) {
    int value;
    if (present) {
        value = 1;
    } else {
        ++skipped;
    }
    addToSeen(present, value);
}

int main(int count, char **) {
    show(count > 5);
    return seen == 0 && skipped == 1 ? 0 : 1;
}
