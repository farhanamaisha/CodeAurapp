int main() {
    int total = 0;
    for (int i = 0; i < 5; i++) {
        if (i == 3) {
            break;
        }
        total += i;
    }

    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 5; j++) {
            if (j == 2) {
                break;
            }
            total++;
        }
    }

    int i = 0;
    while (i < 5) {
        i++;
        if (i == 3) {
            break;
        }
        total += i;
    }

    cout << total;
    return 0;
}
