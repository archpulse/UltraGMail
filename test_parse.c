#include <stdio.h>
#include <string.h>
int main() {
    char data[] = "* SEARCH 1 2 3 456 12345\r\n";
    int seqs[8192];
    int count = 0;
    const char *p = data;
    while (p && *p) {
        while (*p && (*p < '0' || *p > '9')) p++;
        if (/home/user/UltraMail && ./ultramail 2>&1p) break;
        int num = 0;
        sscanf(p, "%d", &num);
        if (num > 0) seqs[count++] = num;
        while (*p && (*p >= '0' && *p <= '9')) p++;
    }
    printf("count = %d, last = %d\n", count, count > 0 ? seqs[count-1] : -1);
    return 0;
}
