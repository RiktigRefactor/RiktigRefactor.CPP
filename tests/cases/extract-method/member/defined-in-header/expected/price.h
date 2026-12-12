#pragma once

struct Price {
    double net;
private:
    double withTax(double rate) const {
        return net * (1 + rate);
    }

public:
    double gross(double rate) const {
        double result = withTax(rate);
        return result;
    }
};
