double mix(double a, double b, double c) __attribute__((optnone));

double mix(double a, double b, double c) {
    double result = /*[*/a * b + c/*]*/;
    return result;
}

int main() { return mix(2.0, 3.0, 4.0) == 10.0 ? 0 : 1; }
