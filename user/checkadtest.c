#include "kernel/types.h"
#include "user/user.h"

#define PTE_A (1 << 6)
#define PTE_D (1 << 7)

int
main(void)
{
  char *p = malloc(4096);
  if (!p) { printf("malloc failed\n"); exit(1); }

  memset(p, 'A', 4096);
  clearad(p, 4096, PTE_A | PTE_D);

  int r;

  r = checkad(p, 4096, PTE_A | PTE_D);
  printf("after clear, A|D: %d (exp 0)\n", r);

  // Чтение: A=1, D=0.
  volatile char c = p[0];
  (void)c;
  r = checkad(p, 4096, PTE_A);
  printf("after read, A: %d (exp 1)\n", r);
  r = checkad(p, 4096, PTE_D);
  printf("after read, D: %d (exp 0)\n", r);

  // Запись: D=1, A=1.
  p[0] = 'X';
  r = checkad(p, 4096, PTE_A | PTE_D);
  printf("after write, A|D: %d (exp 1)\n", r);
}