#include <stdio.h>
/* Tests the "Program input" box under the Output panel. Run it, then type a name + Enter. */
int main(void) {
    char name[64];
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("What is your name? ");
    if (scanf("%63s", name) == 1) printf("Hello, %s!\n", name);
    return 0;
}
