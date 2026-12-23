int retry(int count) {
    const bool forever = true;
    /*[*/while (forever) {
        if (--count < 0) {
            return count;
        }
    }/*]*/
}

int main() { return retry(3) == -1 ? 0 : 1; }
