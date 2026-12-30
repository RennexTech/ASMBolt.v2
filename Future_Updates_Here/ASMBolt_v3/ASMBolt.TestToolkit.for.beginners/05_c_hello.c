/* C with inline assembly (GCC syntax, x86-64) */
#include <stdio.h>

int add_asm(int a, int b)
{
    int result;
    __asm__ volatile("addl %2, %0" : "=r"(result) : "0"(a), "r"(b) : "cc");
    return result;
}

int main(void)
{
    printf("2 + 3 = %d\n", add_asm(2, 3));
    return 0;
}
