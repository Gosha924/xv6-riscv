#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/spinlock.h"
#include "kernel/sleeplock.h"
#include "kernel/fs.h"
#include "kernel/file.h"
#include "kernel/fcntl.h"
#include "user/user.h"

static int failures;

static void
ok(char *msg)
{
  printf("ok    %s\n", msg);
}

static void
bad(char *msg)
{
  printf("fail  %s\n", msg);
  failures++;
}

static int
read_u64(int fd, uint64 *v)
{
  return read(fd, (char *)v, sizeof(*v)) == (int)sizeof(*v);
}

int
main(void)
{
  int fd, i, r;
  uint64 before, after;
  char buf[64];

  printf("pseudo device test (major=%d)\n", PSEUDO);

  fd = open("/null", O_RDWR);
  if (fd < 0) {
    bad("open /null");
  } else {
    r = read(fd, buf, 4);
    if (r == 0)
      ok("null read returns EOF");
    else
      bad("null read did not return EOF");

    r = write(fd, "abc", 3);
    if (r == 3)
      ok("null write succeeds");
    else
      bad("null write failed");
    close(fd);
  }

  fd = open("/zero", O_RDWR);
  if (fd < 0) {
    bad("open /zero");
  } else {
    memset(buf, 0xff, sizeof(buf));
    r = read(fd, buf, 8);
    if (r != 8) {
      bad("zero read size");
    } else {
      for (i = 0; i < 8 && buf[i] == 0; i++)
        ;
      if (i == 8)
        ok("zero read returns zeros");
      else
        bad("zero read returned non-zero data");
    }

    r = write(fd, "x", 1);
    if (r < 0)
      ok("zero write returns error");
    else
      bad("zero write did not return error");
    close(fd);
  }

  fd = open("/nullstat", O_RDWR);
  if (fd < 0) {
    bad("open /nullstat");
  } else {
    r = read(fd, buf, 4);
    if (r < 0)
      ok("nullstat rejects non-8-byte read");
    else
      bad("nullstat accepted non-8-byte read");

    if (!read_u64(fd, &before)) {
      bad("nullstat initial read");
    } else {
      r = write(fd, "0123456789abc", 13);
      if (r == 13)
        ok("nullstat write succeeds");
      else
        bad("nullstat write failed");

      if (!read_u64(fd, &after))
        bad("nullstat count read");
      else if (after - before == 13)
        ok("nullstat counts written bytes");
      else
        bad("nullstat count is wrong");

      if (!read_u64(fd, &before))
        bad("nullstat second read");
      else if (before != after)
        bad("nullstat read changed the counter");
      else
        ok("nullstat read does not change the counter");
    }

    // Several processes write simultaneously; every byte must be counted.
    if (read_u64(fd, &before)) {
      int children = 4;

      for (i = 0; i < children; i++) {
        int pid = fork();

        if (pid < 0) {
          bad("fork");
          children = i;
          break;
        }
        if (pid == 0) {
          char payload[10];
          int j;

          memset(payload, 'x', sizeof(payload));
          for (j = 0; j < 10; j++) {
            if (write(fd, payload, sizeof(payload)) != (int)sizeof(payload))
              exit(1);
          }
          exit(0);
        }
      }

      for (i = 0; i < children; i++) {
        int st;

        if (wait(&st) < 0 || st != 0) {
          bad("concurrent writer");
          break;
        }
      }

      if (i == children) {
        if (!read_u64(fd, &after))
          bad("nullstat concurrent count read");
        else if (after - before == (uint64)(children * 100))
          ok("nullstat counts concurrent writes");
        else
          bad("nullstat lost concurrent writes");
      }
    }
    close(fd);
  }

  printf("failures: %d\n", failures);
  printf("result: %s\n", failures ? "FAIL" : "OK");
  exit(failures ? 1 : 0);
}
