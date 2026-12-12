int recorded = 0;

void note(int value) { recorded += value; }

int main() {
    int amount = 7;
    /*[*/note(amount * 2);/*]*/
    return recorded == 14 ? 0 : 1;
}
