int hits = 0;

void run(bool enabled) {
	/*|*/if (enabled) {
		hits += 1;
		if (hits > 100) {
			hits = 0;
		}
	}
}

int main() {
	run(true);
	run(false);
	return hits == 1 ? 0 : 1;
}
