#pragma once

#include <string>

struct Greeter {
private:
    static std::basic_string<char, std::char_traits<char>, std::allocator<char>> joined(std::string &greeting, const std::string &name) {
        return greeting + name;
    }

public:
    static std::string greet(const std::string &name) {
        std::string greeting = "Hello, ";
        return joined(greeting, name);
    }
};
