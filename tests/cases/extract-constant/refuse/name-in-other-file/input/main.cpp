int other();
int add(int v) {
    return v + /*[*/7/*]*/;
}

int main() { return add(1) == 8 && other() == 1 ? 0 : 1; }
