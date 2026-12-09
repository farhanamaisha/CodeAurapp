int main(void) {
    int i = 0;
    int total = 0;
    while (i < 6) {
        i++;
        if (i == 2) continue;
        if (i == 5) break;
        total += i;
    }

    int d = 0;
    do {
        d++;
        if (d < 3) continue;
        if (d == 5) break;
        total += 10;
    } while (d < 8);

    int f = 0;
    for (f = 0; f < 8; f++) {
        if (f == 1) continue;
        if (f == 5) break;
        total += f;
    }

    int outer = 0;
    int hits = 0;
    while (outer < 3) {
        outer++;
        int inner = 0;
        while (inner < 4) {
            inner++;
            if (inner == 2) continue;
            if (inner == 3) break;
            hits++;
        }
    }

    printf(total);
    printf(d);
    printf(hits);
    return 0;
}
