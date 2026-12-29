#define WIDE 1
#if WIDE
int width() { return 2; }
#else /*[*/// wide/*]*/
int width() { return 1; }
#endif

int main() { return width() - 2; }
