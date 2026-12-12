int main() {
    int values[4] = {3, 5, -2, 7};
    int found = -1;
    /*[*/for (int i = 0; i < 4; ++i) {
        if (values[i] < 0) {
            found = i;
            break;
        }
    }/*]*/
    return found == 2 ? 0 : 1;
}
