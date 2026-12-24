#ifdef WIDE
#define NAME wideCount
#else
#define NAME count
#endif

static int /*|*/helper(int value) { return value + 1; }

int NAME() { return helper(1); }
