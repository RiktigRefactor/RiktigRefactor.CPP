int log[3];
int logged = 0;

void release(int *value) { log[logged++] = *value; }

int main() {
    {
        /*[*/__attribute__((cleanup(release))) int handle = 2;
        log[logged++] = 1;/*]*/
        log[logged++] = 3;
    }
    return log[0] == 1 && log[1] == 3 && log[2] == 2 ? 0 : 1;
}
