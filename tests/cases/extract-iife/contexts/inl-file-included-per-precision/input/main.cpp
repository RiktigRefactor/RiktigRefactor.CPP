double timesDouble(double);
double timesFloat(double);

int main() { return timesDouble(1) == 1 && timesFloat(1e10) == -1 ? 0 : 1; }
