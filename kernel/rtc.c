#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "fs.h"
#include "file.h"
#include "memlayout.h"
#include "riscv.h"
#include "defs.h"
#include "proc.h"

#define RTC_REG(addr) (*(volatile uint32 *)(addr))

// Serializes the LOW/HIGH register pair: reading TIME_LOW latches
// TIME_HIGH inside the Goldfish RTC, so another CPU must not read
// TIME_LOW between our two accesses.
static struct spinlock rtc_lock;

// Reads the 64-bit nanosecond counter.
static uint64
rtc_now(void)
{
  uint32 lo, hi;

  acquire(&rtc_lock);
  lo = RTC_REG(RTC0_TIME_LOW);
  hi = RTC_REG(RTC0_TIME_HIGH);
  release(&rtc_lock);

  return ((uint64)hi << 32) | lo;
}

int
rtcread(int user_dst, uint64 dst, int n, int minor)
{
  uint64 t;

  if (minor != RTC_MINOR)
    return -1;

  // Чтение допустимо ровно на 8 байт.
  if (n != (int)sizeof(uint64))
    return -1;

  t = rtc_now();

  if (either_copyout(user_dst, dst, (char *)&t, sizeof(t)) == -1)
    return -1;

  return (int)sizeof(uint64);
}

int
rtcwrite(int user_src, uint64 src, int n, int minor)
{
  // Запись не поддерживается.
  return -1;
}

void
rtcinit(void)
{
  initlock(&rtc_lock, "rtc");

  devsw[RTC].read = rtcread;
  devsw[RTC].write = rtcwrite;
}
