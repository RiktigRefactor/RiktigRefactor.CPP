unsigned long length() {
    return sizeof(/*[*/"abc"/*]*/);
}

int main() { return length() == 4 ? 0 : 1; }
