#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"

static char digits[] = "0123456789abcdef";

static void
puthex(uchar b)
{
  char out[2];

  out[0] = digits[b >> 4];
  out[1] = digits[b & 0xf];
  write(1, out, sizeof(out));
}

int
main(int argc, char *argv[])
{
  int fd, n, total, r, i;
  char buf[256];

  if (argc != 3) {
    fprintf(2, "usage: hexdump count file\n");
    exit(1);
  }

  n = atoi(argv[1]);
  if (n < 0) {
    fprintf(2, "hexdump: invalid count\n");
    exit(1);
  }

  fd = open(argv[2], O_RDONLY);
  if (fd < 0) {
    fprintf(2, "hexdump: cannot open %s\n", argv[2]);
    exit(1);
  }

  total = 0;
  while (total < n) {
    int want = n - total;

    if (want > (int)sizeof(buf))
      want = sizeof(buf);

    r = read(fd, buf, want);
    if (r < 0) {
      fprintf(2, "Read error\n");
      close(fd);
      exit(1);
    }
    if (r == 0)
      break;

    for (i = 0; i < r; i++) {
      if (total + i > 0)
        write(1, " ", 1);
      puthex((uchar)buf[i]);
    }
    total += r;
  }

  if (total > 0)
    write(1, "\n", 1);

  close(fd);
  exit(0);
}
