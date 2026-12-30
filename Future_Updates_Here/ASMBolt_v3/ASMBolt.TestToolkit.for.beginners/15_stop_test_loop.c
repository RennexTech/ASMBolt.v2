#include <stdio.h>
#include <windows.h>
/* Runs forever. Press Stop (or Shift+F5): the process must die and the button must reset. */
int main(void) {
    for (int i = 1;; ++i) { printf("tick %d\n", i); fflush(stdout); Sleep(500); }
}
