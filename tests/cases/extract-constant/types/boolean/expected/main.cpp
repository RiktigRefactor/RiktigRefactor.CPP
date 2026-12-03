constexpr bool enabled_by_default = true;

bool is_enabled() {
    return enabled_by_default;
}

int main() {
    return is_enabled() ? 0 : 1;
}
