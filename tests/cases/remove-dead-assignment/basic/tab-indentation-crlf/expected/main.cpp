int f() {
	int scratch = 0;
	return 4;
}

int main() {
	return f() == 4 ? 0 : 1;
}
