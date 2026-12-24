extern int otherView __asm__("counter");
__attribute__((weak)) int otherView = 1;

int get();

int main() { return get() == 5 && otherView == 5 ? 0 : 1; }
