namespace first {
int /*keep:|*/one() {
    return 1;
}
}

namespace second {
int /*|*/one() {
    return 1;
}
}

int main() {
    return first::one() == second::one() ? 0 : 1;
}
