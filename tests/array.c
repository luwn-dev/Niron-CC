int add_to(int *p, int n) {
    *p = *p + n;
    return *p;
}

int sum(int a[], int n) {
    int total = 0;
    for (int i = 0; i < n; i++) {
        if (a[i] != 0) add_to(&total, a[i]);
    }
    return total;
}

int main(void) {
    int a[6] = {1, 2, 3};
    int i = 3;
    while (i < 6) {
        a[i] = a[i-1] + 1;
        i++;
    }
    int *p = &a[0];
    if (sum(p, 6) == 21) return sum(a, 6) * 2;
    else return 1;
}
