static int width() {
#ifdef WIDE
    return 2; /*[*/// wide/*]*/
#else
    return 1;
#endif
}

#ifdef WIDE
int main() { return width() - 2; }
#else
int narrow() { return width(); }
#endif
