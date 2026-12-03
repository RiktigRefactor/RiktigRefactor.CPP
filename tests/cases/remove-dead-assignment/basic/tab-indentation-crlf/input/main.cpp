int f() {
	int scratch = 0;
	/*|*/scratch = 3;
	return 4;
}

int main() {
	return f() == 4 ? 0 : 1;
}
