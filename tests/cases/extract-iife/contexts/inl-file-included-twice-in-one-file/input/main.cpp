#define NAME timesDouble
#define REAL double
#include "kernel.inl"
#undef NAME
#undef REAL
#define NAME timesFloat
#define REAL float
#include "kernel.inl"

int main() { return timesDouble(1) == 1 && timesFloat(1e10) == -1 ? 0 : 1; }
