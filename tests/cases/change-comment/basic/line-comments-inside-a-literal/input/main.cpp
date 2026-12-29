#include <cstring>

int main() {
    /*[*/// a URL/*]*/
    const char *url = "http://example.com/*x";
    const char *raw = R"(// no comment
/* none */)";
    return std::strlen(url) == 21 && std::strlen(raw) == 24 ? 0 : 1;
}
