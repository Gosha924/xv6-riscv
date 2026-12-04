#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

static int failures = 0;

static void
delay(int iters)
{
  volatile int i;
  for (i = 0; i < iters; i++)
    ;
}

// Читает ровно 8 байт; возвращает 1 при успехе.
static int
read8(int fd, uint64 *out)
{
  return read(fd, (char *)out, 8) == 8;
}

static void
ok(const char *msg)
{
  printf("ok    %s\n", msg);
}

static void
bad(const char *msg)
{
  printf("fail  %s\n", msg);
  failures++;
}

int
main(void)
{
  int fd, fd2, fd3, r, i;
  uint64 a, b, prev;

  printf("RTC test (major=3, minor=0)\n");
  printf("----------------------------\n");

  // Открываем /rtc; если узла нет — создаём его через mknod.
  fd = open("/rtc", 0);
  if (fd < 0) {
    if (mknod("/rtc", 3, 0) < 0) {
      printf("fail  mknod /rtc\n");
      exit(1);
    }
    fd = open("/rtc", 0);
    if (fd < 0) {
      printf("fail  open /rtc\n");
      exit(1);
    }
  }

  // Пять считываний с паузой: показываем значение и прирост.
  printf("\nsample reads:\n");
  prev = 0;
  for (i = 0; i < 5; i++) {
    if (!read8(fd, &a)) {
      bad("read 8 bytes");
      break;
    }
    printf("      %p  (+%p)\n", (void *)a, (void *)(i == 0 ? 0 : (a - prev)));
    prev = a;
    delay(50000000);
  }

  // Допустим только размер 8 байт; любой другой это ошибка.
  printf("\nsize check (only n==8 allowed):\n");
  {
    static const int sizes[] = {0, 1, 2, 4, 7, 8, 9, 16, 64, 1024, -1, -8};
    char buf[64];
    for (i = 0; i < (int)(sizeof(sizes) / sizeof(sizes[0])); i++) {
      int n = sizes[i];
      r = read(fd, buf, n);
      if (n == 8) {
        if (r == 8)
          ok("n=8 -> 8 bytes");
        else
          bad("n=8 -> not 8 bytes");
      } else {
        if (r < 0)
          ok("n=%d -> error");
        else
          bad("n=%d -> no error");
      }
    }
  }

  // Чтение по несуществующему дескриптору.
  printf("\nbad fd:\n");
  r = read(999, (char *)&a, 8);
  if (r < 0)
    ok("read(999) -> error");
  else
    bad("read(999) -> no error");

  // Запись запрещена; чтение при O_WRONLY это ошибка.
  printf("\naccess modes:\n");
  fd3 = open("/rtc", 1); // O_WRONLY
  if (fd3 < 0) {
    bad("open O_WRONLY");
  } else {
    r = write(fd3, (char *)&a, 8);
    if (r < 0)
      ok("write -> error");
    else
      bad("write -> no error");

    r = read(fd3, (char *)&a, 8);
    if (r < 0)
      ok("read on O_WRONLY -> error");
    else
      bad("read on O_WRONLY -> no error");

    close(fd3);
  }

  // Узел с minor=1 должен давать ошибку чтения.
  printf("\nminor check:\n");
  unlink("/rtc1");
  if (mknod("/rtc1", 3, 1) < 0) {
    bad("mknod minor=1");
  } else {
    fd2 = open("/rtc1", 0);
    if (fd2 < 0) {
      bad("open minor=1");
    } else {
      r = read(fd2, (char *)&a, 8);
      if (r < 0)
        ok("read minor=1 -> error");
      else
        bad("read minor=1 -> no error");
      close(fd2);
    }
    unlink("/rtc1");
  }

  // Проверка, что счётчик идёт вперёд (изменились младшие 32 бита).
  printf("\nliveness:\n");
  if (!read8(fd, &a)) {
    bad("read before delay");
  } else {
    uint32 lo1 = (uint32)a;
    delay(100000000);
    if (!read8(fd, &b)) {
      bad("read after delay");
    } else {
      uint32 lo2 = (uint32)b;
      if (b > a && lo1 != lo2)
        ok("counter advanced");
      else
        bad("counter did not advance");
    }
  }

  close(fd);

  printf("\n----------------------------\n");
  printf("failures: %d\n", failures);
  printf("result: %s\n", failures ? "FAIL" : "OK");

  exit(failures ? 1 : 0);
}
