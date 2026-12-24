int measured() { return 7; }

constexpr int limit(int kind) {
    return kind == 0 ? 3 : /*[*/(sizeof(int) >= 2 ? measured() : 1)/*]*/;
}

constinit int fixedLimit = limit(0);

int main() { return fixedLimit == 3 && limit(1) == 7 ? 0 : 1; }
