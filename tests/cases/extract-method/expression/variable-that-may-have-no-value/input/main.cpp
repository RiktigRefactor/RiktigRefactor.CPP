int seen = 0;
int skipped = 0;

void show(bool present) {
    int value;
    if (present) {
        value = 1;
    } else {
        ++skipped;
    }
    /*[*/if (present) {
        seen += value;
    }/*]*/
}

int main(int count, char **) {
    show(count > 5);
    return seen == 0 && skipped == 1 ? 0 : 1;
}
