constexpr int chosen(bool present) {
    int value;
    if (present) {
        value = 4;
    }
    int result = 2;
    /*[*/if (present) {
        result = value;
    }/*]*/
    return result;
}

extern int absent;
int seenByAnEarlierInitializer = absent;
int absent = chosen(false);

int main() { return seenByAnEarlierInitializer == 2 && chosen(true) == 4 ? 0 : 1; }
