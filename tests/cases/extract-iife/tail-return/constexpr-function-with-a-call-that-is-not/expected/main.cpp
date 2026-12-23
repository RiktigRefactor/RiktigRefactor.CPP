int measured() { return 7; }

constexpr int limit(int kind) {
    return [](int kind) -> int {
        if (kind == 0) {
            return 3;
        }
        return measured();
    }(kind);
}

constinit int fixedLimit = limit(0);

int main() { return fixedLimit == 3 && limit(1) == 7 ? 0 : 1; }
