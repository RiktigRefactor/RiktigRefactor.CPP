int measured() { return 7; }

static constexpr int extracted(int kind) {
    if (kind == 0) {
        return 3;
    }
    return measured();
}

constexpr int limit(int kind) {
    return extracted(kind);
}

constinit int fixedLimit = limit(0);

int main() { return fixedLimit == 3 && limit(1) == 7 ? 0 : 1; }
