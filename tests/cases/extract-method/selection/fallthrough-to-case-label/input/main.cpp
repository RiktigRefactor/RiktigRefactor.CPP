int classify(int kind) {
    int result = 0;
    switch (kind) {
    case 1:
        result += 1;
        /*[*/[[fallthrough]];/*]*/
    case 2:
        result += 2;
        break;
    }
    return result;
}

int main() {
    return classify(1) == 3 ? 0 : 1;
}
