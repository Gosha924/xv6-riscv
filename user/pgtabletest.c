#include "kernel/types.h"
#include "kernel/riscv.h"
#include "user/user.h"

volatile char g_var __attribute__((aligned(PGSIZE)));
volatile char g_guard[PGSIZE] __attribute__((aligned(PGSIZE)));

static int failures;

static void
check(int cond, char *msg)
{
  if (cond) {
    printf("ok    %s\n", msg);
  } else {
    printf("FAIL  %s\n", msg);
    failures++;
  }
}

int
main(void)
{
  volatile char s_var;
  volatile char s_arr[128];
  volatile char sink;
  char *heap, *end, *tricky;
  int heapsz, i;

  printf("=== 1. page table at program start ===\n");
  pgtable();

  // Global and stack variables, plus a stack array.
  g_var = 0x11;
  s_var = 0x22;
  s_arr[0] = 0x33;
  s_arr[127] = 0x44;

  check(checkflags((void *)&g_var, 1, PTE_A | PTE_D) == 1,
        "global: write sets A and D");
  check(clearflags((void *)&g_var, 1, PTE_A | PTE_D) == 0,
        "global: clear A and D");
  check(checkflags((void *)&g_var, 1, PTE_A | PTE_D) == 0,
        "global: A and D are clear");

  sink = g_var;
  check(checkflags((void *)&g_var, 1, PTE_A) == 1,
        "global: read sets A");
  check(checkflags((void *)&g_var, 1, PTE_D) == 0,
        "global: read does not set D");

  g_var = 0x12;
  check(checkflags((void *)&g_var, 1, PTE_D) == 1,
        "global: write sets D");
  check(clearflags((void *)&g_var, 1, PTE_D) == 0,
        "global: clear only D");
  check(checkflags((void *)&g_var, 1, PTE_D) == 0,
        "global: D is clear after clearing D");
  check(checkflags((void *)&g_var, 1, PTE_A) == 1,
        "global: A remains set after clearing D");

  check(checkflags((void *)&s_var, 1, PTE_A | PTE_D) == 1,
        "stack variable: write sets A and D");
  check(checkflags((void *)s_arr, sizeof(s_arr), PTE_A | PTE_D) == 1,
        "stack array: elements set A and D");

  // Allocate a multi-page heap array directly from the process break.
  heapsz = 4 * PGSIZE;
  heap = sbrk(heapsz);
  if (heap == SBRK_ERROR) {
    printf("FAIL  sbrk failed\n");
    exit(1);
  }

  printf("\n=== 2. after allocating %d bytes of heap (%d pages) ===\n",
         heapsz, heapsz / PGSIZE);
  pgtable();

  // Touch every heap page
  for (i = 0; i < heapsz; i += PGSIZE)
    heap[i] = (char)(i / PGSIZE);

  check(checkflags((void *)heap, heapsz, PTE_A | PTE_D) == 1,
        "heap array: write sets A and D on its pages");

  check(clearflags((void *)heap, heapsz, PTE_A | PTE_D) == 0,
        "heap array: clear A and D on all pages");
  check(checkflags((void *)heap, heapsz, PTE_A | PTE_D) == 0,
        "heap array: A and D are clear on all pages");

  printf("\n=== 3. after clearing A and D on global, stack and heap ===\n");
  check(clearflags((void *)&g_var, 1, PTE_A | PTE_D) == 0,
        "global: clear before final table dump");
  // Do not call/check/printf after clearing the stack page here:
  // all of those touch user stack and would set A/D again before dump.
  clearflags((void *)&s_var, 1, PTE_A | PTE_D);
  pgtable();
  printf("stack: clear before final table dump (see page 0x007 above)\n");
  sink = g_var;
  sink = s_var;
  for (i = 0; i < heapsz; i += PGSIZE)
    sink += heap[i];
  (void)sink;

  check(checkflags((void *)&g_var, 1, PTE_A) == 1,
        "global: A appears after read");
  check(checkflags((void *)&g_var, 1, PTE_D) == 0,
        "global: D still clear after read");
  check(checkflags((void *)heap, heapsz, PTE_A) == 1,
        "heap: A appears after read");
  check(checkflags((void *)heap, heapsz, PTE_D) == 0,
        "heap: D still clear after read");

  printf("\n=== 4. after reading data (A set, D clear) ===\n");
  pgtable();

  // Modify one element on every heap page and on the global/stack pages.
  g_var = 0x31;
  s_var = 0x32;
  for (i = 0; i < heapsz; i += PGSIZE)
    heap[i] = (char)(i / PGSIZE + 1);

  check(checkflags((void *)&g_var, 1, PTE_D) == 1,
        "global: D appears after write");
  check(checkflags((void *)heap, heapsz, PTE_D) == 1,
        "heap: D appears after write");

  printf("\n=== 5. after modifying data (A and D set) ===\n");
  pgtable();

  // A buffer whose start and end are in different pages, with the
  // end offset in its page smaller than the start offset.
  tricky = heap + PGSIZE - 8;
  tricky[0] = 'A';
  tricky[15] = 'B';
  check(clearflags((void *)tricky, 16, PTE_A | PTE_D) == 0,
        "unaligned buffer: clear across page boundary");
  check(checkflags((void *)tricky, 16, PTE_A | PTE_D) == 0,
        "unaligned buffer: both pages cleared");
  sink = tricky[15];
  (void)sink;
  check(checkflags((void *)tricky, 16, PTE_A) == 1,
        "unaligned buffer: read sets A in the end page");
  check(clearflags((void *)tricky, 16, PTE_A | PTE_D) == 0,
        "unaligned buffer: clear again");
  tricky[0] = 'C';
  check(checkflags((void *)tricky, 16, PTE_D) == 1,
        "unaligned buffer: write sets D in the start page");

  // Only the pages covered by the buffer must be changed.
  for (i = 0; i < heapsz; i += PGSIZE)
    heap[i] = (char)(i / PGSIZE + 2);
  check(clearflags((void *)(heap + PGSIZE), PGSIZE, PTE_A | PTE_D) == 0,
        "single-page buffer: clear one heap page");
  check(checkflags((void *)heap, PGSIZE, PTE_A | PTE_D) == 1,
        "single-page buffer: previous page unchanged");
  check(checkflags((void *)(heap + PGSIZE), PGSIZE, PTE_A | PTE_D) == 0,
        "single-page buffer: target page cleared");
  check(checkflags((void *)(heap + 2 * PGSIZE), PGSIZE, PTE_A | PTE_D) == 1,
        "single-page buffer: next page unchanged");

  // Invalid masks and invalid buffers must fail.
  check(checkflags((void *)&g_var, 1, PTE_V) == -1,
        "invalid check mask rejected");
  check(clearflags((void *)&g_var, 1, PTE_R) == -1,
        "invalid clear mask rejected");
  check(clearflags((void *)&g_var, -1, PTE_A) == -1,
        "negative length rejected");
  check(checkflags((void *)(uint64)MAXVA, 1, PTE_A) == -1,
        "address at MAXVA rejected");
  check(checkflags((void *)(uint64)(MAXVA - 1), 2, PTE_A) == -1,
        "range crossing MAXVA rejected");
  check(clearflags((void *)(PGROUNDDOWN((uint64)&s_var) - PGSIZE), 1, PTE_A) ==
            -1,
        "stack guard page rejected");

  end = sbrk(0);
  heap[heapsz - 1] = 'Z';
  check(clearflags((void *)(end - PGSIZE), 2 * PGSIZE, PTE_A | PTE_D) == -1,
        "buffer crossing end of address space rejected");
  check(checkflags((void *)(end - PGSIZE), PGSIZE, PTE_A | PTE_D) == 1,
        "failed clear did not modify mapped page");

  // Release the heap and show that its mappings disappear.
  if (sbrk(-heapsz) == SBRK_ERROR) {
    printf("FAIL  sbrk(-heapsz) failed\n");
    failures++;
  }
  check(checkflags((void *)heap, 1, PTE_A) == -1,
        "released heap is no longer mapped");

  printf("\n=== 6. after releasing the heap ===\n");
  pgtable();

  printf("\nresult: %s (%d failures)\n", failures ? "FAIL" : "OK", failures);
  exit(failures ? 1 : 0);
}
