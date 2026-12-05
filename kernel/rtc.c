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

// Смещения регистров
#define RTC_TIME_LOW  0x00   // младшие 32 бита счётчика
#define RTC_TIME_HIGH 0x04   // старшие 32 бита счётчика

#define RTC_REG(reg) (*(volatile uint32 *)(RTC0 + (reg)))

// Читает 64-битный счётчик
static uint64
rtc_now(void)
{
  uint32 lo, hi;

  do {
    hi = RTC_REG(RTC_TIME_HIGH);
    lo = RTC_REG(RTC_TIME_LOW);
  } while (hi != RTC_REG(RTC_TIME_HIGH));

  return ((uint64)hi << 32) | lo;
}

int
rtcread(int user_dst, uint64 dst, int n, int minor)
{
  uint64 t;

  // Поддерживается только minor 0.
  if (minor != 0)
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
  devsw[RTC].read = rtcread;
  devsw[RTC].write = rtcwrite;
}
