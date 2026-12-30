#include <stdio.h>
int main(void) {
    int unused_variable = 5;      /* warning: unused variable (line 3) */
    printf("Built with a warning, still runs.\n");
    return 0;
}
