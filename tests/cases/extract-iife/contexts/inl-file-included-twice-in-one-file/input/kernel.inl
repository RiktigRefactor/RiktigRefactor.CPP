double NAME(double value) {
    REAL scaled = static_cast<REAL>(value);
    REAL product = /*[*/scaled * 1e30f/*]*/;
    return product > 1e38f ? -1 : 1;
}
