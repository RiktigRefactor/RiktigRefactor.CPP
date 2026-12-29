#define JOIN2(a, b) a##b
#define JOIN(a, b) JOIN2(a, b)
#define UNIQUE JOIN(unique_, __LINE__)

/*[*/// the first/*]*/
int UNIQUE = 1;
int UNIQUE = 2;

int main() { return 0; }
