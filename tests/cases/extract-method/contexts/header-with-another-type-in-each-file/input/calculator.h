#pragma once

struct Calculator {
    static double quarter(int number) {
        auto product = number * SCALE;
        return /*[*/product / 4/*]*/;
    }
};
