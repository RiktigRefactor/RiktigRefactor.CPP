struct NAME {
    static int twice(int value) {
        int before = value;
        return /*[*/bump(value)/*]*/ + value - before;
    }
};
