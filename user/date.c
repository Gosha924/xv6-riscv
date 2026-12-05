#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

// Деление 64-битного числа на 32-битный делитель.
// В xv6 нет libgcc, поэтому __udivdi3 недоступен.
static uint64
div64(uint64 num, uint32 den, uint32 *rem)
{
  uint64 q = 0;
  uint64 r = 0;
  int i;

  for (i = 63; i >= 0; i--) {
    r = (r << 1) | ((num >> i) & 1);
    if (r >= den) {
      r -= den;
      q |= ((uint64)1 << i);
    }
  }
  *rem = (uint32)r;
  return q;
}

// Печатает v десятичным числом, добивая нулями до width знаков.
static void
print_pad(int v, int width)
{
  char buf[16];
  int i = 0;

  do {
    buf[i++] = '0' + (v % 10);
    v /= 10;
  } while (v > 0);

  while (i < width)
    buf[i++] = '0';

  while (i > 0)
    printf("%c", buf[--i]);
}

// Переводит дни от 1970-01-01 в год/месяц/день.
static void
days_to_ymd(int days, int *y, int *m, int *d)
{
  int z = days + 719468;
  int era = (z >= 0 ? z : z - 146096) / 146097;
  int doe = z - era * 146097;
  int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  int yy = yoe + era * 400;
  int doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  int mp = (5 * doy + 2) / 153;
  int dd = doy - (153 * mp + 2) / 5 + 1;
  int mm = mp < 10 ? mp + 3 : mp - 9;

  *y = yy + (mm <= 2);
  *m = mm;
  *d = dd;
}

int
main(void)
{
  int fd;
  uint64 ns, sec, days64;
  uint32 frac, daysec;
  int y, mo, d, h, mi, s, days, tod;

  fd = open("/rtc", 0);
  if (fd < 0) {
    printf("date: cannot open /rtc\n");
    exit(1);
  }
  if (read(fd, (char *)&ns, 8) != 8) {
    printf("date: read failed\n");
    exit(1);
  }
  close(fd);

  // ns / 1e9 -> секунды, остаток — наносекунды (доли секунды).
  sec = div64(ns, 1000000000, &frac);

  // Отдельно делим на 86400, чтобы не зависеть от libgcc
  // и не ограничиваться 32-битными секундами.
  days64 = div64(sec, 86400, &daysec);
  days = (int)days64;
  tod = (int)daysec; // время суток в секундах
  h = tod / 3600;
  mi = (tod % 3600) / 60;
  s = tod % 60;

  days_to_ymd(days, &y, &mo, &d);

  print_pad(d, 2);
  printf(".");
  print_pad(mo, 2);
  printf(".");
  print_pad(y, 4);
  printf(" ");
  print_pad(h, 2);
  printf(":");
  print_pad(mi, 2);
  printf(":");
  print_pad(s, 2);
  printf(".");
  print_pad((int)frac, 9);
  printf("\n");

  exit(0);
}
