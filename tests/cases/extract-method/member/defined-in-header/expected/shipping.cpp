#include "price.h"

double shipping(const Price &price) { return price.gross(0.5); }
