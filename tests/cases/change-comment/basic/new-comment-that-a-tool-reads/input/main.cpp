int kind(int x) {
    int result = 0;
    switch (x) {
    case 1:
        result = 1;
        /*[*/// goes on/*]*/
    default:
        result += 2;
    }
    return result;
}

int main() { return kind(1) == 3 && kind(2) == 2 ? 0 : 1; }
