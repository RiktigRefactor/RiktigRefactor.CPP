#pragma once

struct Price {
    double net;
    double gross(double rate) const {
        double result = /*[*/net * (1 + rate)/*]*/;
        return result;
    }
};
