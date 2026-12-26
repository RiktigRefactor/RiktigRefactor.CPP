int main() {
    int result = 1;
    /*[*/asm goto("" :::: done);/*]*/
    result = 0;
done:
    return result;
}
