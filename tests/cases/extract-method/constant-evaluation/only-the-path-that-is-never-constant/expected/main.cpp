int measured() { return 7; }

static int extracted() {
    return measured() + 1;
}

constexpr int limit(int kind) {
    return kind == 0 ? 3 : extracted();
}

constinit int fixedLimit = limit(0);

int main() { return fixedLimit == 3 && limit(1) == 8 ? 0 : 1; }
