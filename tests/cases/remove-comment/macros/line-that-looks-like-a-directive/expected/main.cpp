#define WIDE 1
#if WIDE
int width() { return 2; }
#endif

int main() { return width() - 2; }
