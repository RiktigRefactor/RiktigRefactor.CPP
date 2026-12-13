int main() {
    constexpr int fixed = 7;
    /*[*/static_assert(fixed == 7);/*]*/
    return fixed == 7 ? 0 : 1;
}
