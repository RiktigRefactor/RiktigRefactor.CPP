extern "C" __SIZE_TYPE__ strlen(const char *text);

constexpr int width(int kind) {
    return kind == 0 ? 3 : /*[*/static_cast<int>(strlen("abcde"))/*]*/;
}

extern int fixedWidth;
int widthSeenByAnEarlierInitializer = fixedWidth;
int fixedWidth = width(1);

int main() { return widthSeenByAnEarlierInitializer == 5 && width(0) == 3 ? 0 : 1; }
