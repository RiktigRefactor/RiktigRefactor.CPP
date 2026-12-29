#define WIDE 1
#if WIDE
int width() { return 2; }
#else
int width() { return 1; }
#endif /*[*/// wide/*]*/

int main() { return width() - 2; }
