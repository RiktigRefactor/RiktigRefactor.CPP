struct Flags {
    unsigned level : 3;
};

static struct Flags flags = {2};

int main(void) {
    int below = (/*[*/(flags.level += 1)/*]*/ - 5) < 0;
    return below == 1 ? 0 : 1;
}
