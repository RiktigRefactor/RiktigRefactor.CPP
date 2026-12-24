#ifdef WIDE
using Number = double;
#define NAME wideHalf
#else
using Number = int;
#define NAME half
#endif

double NAME(int value) {
    decltype(Number() + 0) number = value;
    return /*[*/number / 2/*]*/;
}
