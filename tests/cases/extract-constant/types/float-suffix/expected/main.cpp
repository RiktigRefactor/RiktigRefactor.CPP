constexpr float half = 0.5f;

float half_of(float value) {
    return value * half;
}

int main() {
    return half_of(3.0f) == 1.5f ? 0 : 1;
}
