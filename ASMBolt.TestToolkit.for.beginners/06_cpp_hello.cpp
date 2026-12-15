// C++ with inline assembly (GCC syntax, x86-64)
#include <iostream>

int main()
{
    int value = 41;
    __asm__ volatile("incl %0" : "+r"(value) :: "cc");
    std::cout << "value = " << value << '\n';
}
