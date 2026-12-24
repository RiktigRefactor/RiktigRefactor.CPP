extern int otherView __asm__("counter");

int get();

int main() { return get() == 5 ? 0 : 1; }
