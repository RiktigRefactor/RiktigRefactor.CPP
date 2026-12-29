int f(int a, bool b = false, int c = 0) { return b ? 0 : a + c; }

int main() { return f(/*[*//* x *//*]*/ 4) - 4; }
