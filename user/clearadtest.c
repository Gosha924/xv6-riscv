#include "kernel/types.h"
#include "user/user.h"

#define PTE_A (1 << 6)
#define PTE_D (1 << 7)

int
main(void)
{
  char *p = malloc(4096);
  if (!p) {
    printf("malloc failed\n");
    exit(1);
  }
  memset(p, 'A', 4096);

  printf("---before clearad (A/D should be set on new page)---\n");
  pgtable();

  if (clearad(p, 4096, PTE_A | PTE_D) < 0) {
    printf("clearad failed\n");
    exit(1);
  }

  printf("---after clearad (A/D should be cleared)---\n");
  pgtable();

  if (clearad(p, 4096, 0) != -1)
    printf("expected err mask=0\n");
  if (clearad(p, 4096, 1 << 20) != -1)
    printf("expected err bad bit\n");

  exit(0);
}