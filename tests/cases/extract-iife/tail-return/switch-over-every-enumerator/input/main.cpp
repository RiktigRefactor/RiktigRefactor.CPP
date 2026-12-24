enum class Light { Red, Green };

int seconds(Light light) {
    /*[*/switch (light) {
    case Light::Red:
        return 30;
    case Light::Green:
        return 40;
    }/*]*/
}

int main() { return seconds(Light::Red) == 30 && seconds(Light::Green) == 40 ? 0 : 1; }
