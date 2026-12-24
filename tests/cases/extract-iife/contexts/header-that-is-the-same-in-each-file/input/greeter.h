#pragma once

#include <string>

struct Greeter {
    static std::string greet(const std::string &name) {
        std::string greeting = "Hello, ";
        return /*[*/greeting + name/*]*/;
    }
};
