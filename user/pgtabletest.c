#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  printf("=== pid=%d: before allocation ===\n", getpid());
  pgtable();

  char *p = malloc(4096);
  if (p == 0) {
    printf("malloc failed\n");
    exit(1);
  }
  memset(p, 'A', 4096);

  printf("\n=== after touching one page ===\n");
  pgtable();

  exit(0);
}