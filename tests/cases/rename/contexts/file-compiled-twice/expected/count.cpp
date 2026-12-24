#ifdef WIDE
#define NAME wideCount
#else
#define NAME count
#endif

static int successor(int value) { return value + 1; }

int NAME() { return successor(1); }
