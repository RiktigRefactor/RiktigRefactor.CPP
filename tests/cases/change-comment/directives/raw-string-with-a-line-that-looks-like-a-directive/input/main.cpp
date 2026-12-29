static int width() {
#ifdef WIDE
const char *text = R"(
#else
)";
    if (text[1] != '#') return 0;
/*[*/// wide/*]*/
    return 2;
#else
    return 1;
#endif
}

#ifdef WIDE
int wide() { return width(); }
#else
int wide();

int main() { return wide() == 2 && width() == 1 ? 0 : 1; }
#endif
