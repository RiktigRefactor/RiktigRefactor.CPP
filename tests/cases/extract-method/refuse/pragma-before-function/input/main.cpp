#pragma clang diagnostic ignored "-Wunused-variable"
double mix(double a, double b, double c) {
    double result = /*[*/a * b + c/*]*/;
    return result;
}

int main() { return mix(2.0, 3.0, 4.0) == 10.0 ? 0 : 1; }
