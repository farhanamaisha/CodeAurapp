int main() {
    int total = 0;
    for (int i = 0; i < 5; i++) {
        if (i == 2) {
            continue;
        }
        total += i;
    }

    int i = 0;
    while (i < 5) {
        i++;
        if (i == 3) {
            continue;
        }
        total += i;
    }

    cout << total;
    return 0;
}
