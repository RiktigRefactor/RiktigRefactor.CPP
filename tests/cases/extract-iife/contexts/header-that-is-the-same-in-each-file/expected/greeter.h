#pragma once

#include <string>

struct Greeter {
    static std::string greet(const std::string &name) {
        std::string greeting = "Hello, ";
        return [](std::string &greeting, const std::string &name) { return greeting + name; }(greeting, name);
    }
};
