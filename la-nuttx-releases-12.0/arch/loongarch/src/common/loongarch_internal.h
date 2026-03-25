
/****************************************************************************
 * arch/loongarch/src/common/loongarch_internal.h
 *
 * Licensed to the Apache Software Foundation (ASF) under one or more
 * contributor license agreements.  See the NOTICE file distributed with
 * this work for additional information regarding copyright ownership.  The
 * ASF licenses this file to you under the Apache License, Version 2.0 (the
 * "License"); you may not use this file except in compliance with the
 * License.  You may obtain a copy of the License at
 *
 *   http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS, WITHOUT
 * WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.  See the
 * License for the specific language governing permissions and limitations
 * under the License.
 *
 ****************************************************************************/

#ifndef __ARCH_LOONGARCH_SRC_COMMON_LOONGARCH_INTERNAL_H
#define __ARCH_LOONGARCH_SRC_COMMON_LOONGARCH_INTERNAL_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#ifndef __ASSEMBLY__
#  include <nuttx/compiler.h>
#  include <sys/types.h>
#  include <stdint.h>
#  include <syscall.h>
#  include <larchintrin.h>
#endif

#include <nuttx/irq.h>

#include "loongarch_common_memorymap.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/
#ifdef CONFIG_ARCH_FPU
#  ifdef CONFIG_ARCH_LA32
#     define FLOAD     __STR(fld.s)
#     define FSTORE    __STR(fst.s)
#  else
#     define FLOAD     __STR(fld.d)
#     define FSTORE    __STR(fst.d)
#  endif
#endif

#ifdef CONFIG_ARCH_LA32
#  define REGLOAD   __STR(ld.w)
#  define REGSTORE  __STR(st.w)
#else
#  define REGLOAD   __STR(ld.d)
#  define REGSTORE  __STR(st.d)
#endif

/* This is the value used to mark the stack for subsequent stack monitoring
 * logic.
 */

#define STACK_COLOR    0xdeadbeef
#define INTSTACK_COLOR 0xdeadbeef
#define HEAP_COLOR     'h'

/* RISC-V requires a 16-byte stack alignment. */

#define STACK_ALIGNMENT     16
#define STACK_FRAME_SIZE    __XSTR(STACK_ALIGNMENT)

/* Stack alignment macros */

#define STACK_ALIGN_MASK    (STACK_ALIGNMENT - 1)
#define STACK_ALIGN_DOWN(a) ((a) & ~STACK_ALIGN_MASK)
#define STACK_ALIGN_UP(a)   (((a) + STACK_ALIGN_MASK) & ~STACK_ALIGN_MASK)

/* Format output with register width and hex */

#ifdef CONFIG_ARCH_LA32
#  define PRIxREG "08" PRIxPTR
#else
#  define PRIxREG "016" PRIxPTR
#endif

/* In the RISC-V model, the state is saved in stack,
 * only a reference stored in TCB.
 */

#define loongarch_savestate(regs) (regs = (uintptr_t *)CURRENT_REGS)
#define loongarch_restorestate(regs) (CURRENT_REGS = regs)

/* Determine which (if any) console driver to use.  If a console is enabled
 * and no other console device is specified, then a serial console is
 * assumed.
 */

#ifndef CONFIG_DEV_CONSOLE
#  undef  USE_SERIALDRIVER
#  undef  USE_EARLYSERIALINIT
#else
#  if defined(CONFIG_CONSOLE_SYSLOG)
#    undef  USE_SERIALDRIVER
#    undef  USE_EARLYSERIALINIT
#  else
#    define USE_SERIALDRIVER 1
#    define USE_EARLYSERIALINIT 1
#  endif
#endif

/* Return values from riscv_check_pmp_access */

#define PMP_ACCESS_OFF      (0)     /* Access for area not set */
#define PMP_ACCESS_DENIED   (-1)    /* Access set and denied */
#define PMP_ACCESS_FULL     (1)     /* Access set and allowed */

#ifndef __ASSEMBLY__

#define getreg8(a)          (*(volatile uint8_t *)(a))
#define putreg8(v,a)        (*(volatile uint8_t *)(a) = (v))
#define getreg16(a)         (*(volatile uint16_t *)(a))
#define putreg16(v,a)       (*(volatile uint16_t *)(a) = (v))
#define getreg32(a)         (*(volatile uint32_t *)(a))
#define putreg32(v,a)       (*(volatile uint32_t *)(a) = (v))
#define getreg64(a)         (*(volatile uint64_t *)(a))
#define putreg64(v,a)       (*(volatile uint64_t *)(a) = (v))

/* LoongArch IOCSR read/write*/
static inline unsigned int iocsr_read32(unsigned int reg)
{
	return __iocsrrd_w(reg);
}

static inline unsigned long iocsr_read64(unsigned int reg)
{
	return __iocsrrd_d(reg);
}

static inline void iocsr_write32(unsigned int val, unsigned int reg)
{
	__iocsrwr_w(val, reg);
}

static inline void iocsr_write64(unsigned long val, unsigned int reg)
{
	__iocsrwr_d(val, reg);
}

#define READ_CSR32(reg) __csrrd(reg)

#define READ_CSR64(reg) __dcsrrd(reg)

#define READ_AND_SET_CSR(reg, bits) __dcsrxchg(bits, bits, reg)

#define WRITE_CSR64(reg, val) __dcsrwr(val, reg)

#define WRITE_CSR32(reg, val) __csrwr(val, reg)

#ifndef __dcsrxchg
#define __dcsrxchg(val, mask, reg) \
  ({ \
    unsigned long __v = (unsigned long)(val); \
    unsigned long __m = (unsigned long)(mask); \
    __asm__ __volatile__ ( \
      "csrxchg %0, %1, %2" \
      : "+r" (__v) \
      : "r" (__m), "i" (reg) \
      : "memory" \
    ); \
    __v; \
  })
#endif

/* 补全 CSR 读取函数 */
#ifndef __dcsrrd
#define __dcsrrd(reg) \
  ({ \
    unsigned long __v; \
    __asm__ __volatile__ ( \
      "csrrd %0, %1" \
      : "=r" (__v) \
      : "i" (reg) \
      : "memory" \
    ); \
    __v; \
  })
#endif

/* 补全 CSR 写入函数 (这就是你刚刚报错缺少的那个) */
#ifndef __dcsrwr
#define __dcsrwr(val, reg) \
  ({ \
    unsigned long __v = (unsigned long)(val); \
    __asm__ __volatile__ ( \
      "csrwr %0, %1" \
      : "+r" (__v) \
      : "i" (reg) \
      : "memory" \
    ); \
    __v; \
  })
#endif

/* 补全 32位 CSR 读取函数 */
#ifndef __csrrd
#define __csrrd(reg) \
  ({ \
    unsigned int __v; \
    __asm__ __volatile__ ( \
      "csrrd %0, %1" \
      : "=r" (__v) \
      : "i" (reg) \
      : "memory" \
    ); \
    __v; \
  })
#endif

/* 补全 32位 CSR 写入函数 */
#ifndef __csrwr
#define __csrwr(val, reg) \
  ({ \
    unsigned int __v = (unsigned int)(val); \
    __asm__ __volatile__ ( \
      "csrwr %0, %1" \
      : "+r" (__v) \
      : "i" (reg) \
      : "memory" \
    ); \
    __v; \
  })
#endif

#define SET_CSR(reg, bits) __dcsrxchg(bits, bits, reg)

#define CLEAR_CSR(reg, bits) __dcsrxchg(0, bits, reg)

#endif

/****************************************************************************
 * Public Types
 ****************************************************************************/

#undef EXTERN
#if defined(__cplusplus)
#define EXTERN extern "C"
extern "C"
{
#else
#define EXTERN extern
#endif

/****************************************************************************
* Public Function Prototypes
  ***************************************************************************/

#ifndef __ASSEMBLY__
/* Atomic modification of registers */

void modifyreg32(uintptr_t addr, uint32_t clearbits, uint32_t setbits);
void modifyreg64(uintptr_t addr, uint64_t clearbits, uint64_t setbits);

/* Memory allocation ********************************************************/

#if CONFIG_MM_REGIONS > 1
void loongarch_addregion(void);
#else
# define loongarch_addregion()
#endif

/* IRQ initialization *******************************************************/

void riscv_ack_irq(int irq);

void loongarch_copystate(uintptr_t *dest, uintptr_t *src);

void loongarch_sigdeliver(void);
int loongarch_swint(int irq, void *context, void *arg);
uintptr_t loongarch_get_newprmd(void);
void loongarch_exception_attach(void);

#ifdef CONFIG_ARCH_FPU
void loongarch_fpuconfig(void);
#else
#  define loongarch_fpuconfig()
#endif

/* RISC-V PMP Config ********************************************************/

int riscv_config_pmp_region(uintptr_t region, uintptr_t attr,
                            uintptr_t base, uintptr_t size);

int riscv_check_pmp_access(uintptr_t attr, uintptr_t base, uintptr_t size);
int riscv_configured_pmp_regions(void);
int riscv_next_free_pmp_region(void);

/* RISC-V SBI wrappers ******************************************************/

#ifdef CONFIG_ARCH_USE_S_MODE
void riscv_sbi_set_timer(uint64_t stime_value);
uint64_t riscv_sbi_get_time(void);
#endif

/* Power management *********************************************************/

#ifdef CONFIG_PM
void loongarch_pminitialize(void);
#else
#  define loongarch_pminitialize()
#endif

/* DMA **********************************************************************/

#ifdef CONFIG_ARCH_DMA
void weak_function loongarch_dma_initialize(void);
#endif

/* Low level serial output **************************************************/

void riscv_lowputc(char ch);
void riscv_lowputs(const char *str);

#ifdef USE_SERIALDRIVER
void loongarch_serialinit(void);
#endif

#ifdef USE_EARLYSERIALINIT
void riscv_earlyserialinit(void);
#endif

/* Networking ***************************************************************/

/* Defined in board/xyz_network.c for board-specific Ethernet
 * implementations, or chip/xyx_ethernet.c for chip-specific Ethernet
 * implementations.
 */

#if defined(CONFIG_NET) && !defined(CONFIG_NETDEV_LATEINIT)
void loongarch_netinitialize(void);
#else
# define loongarch_netinitialize()
#endif

/* Exception Handler ********************************************************/

uintptr_t *loongarch_doirq(int irq, uintptr_t *regs);
int riscv_exception(int mcause, void *regs, void *args);
int riscv_misaligned(int irq, void *context, void *arg);

/* Debug ********************************************************************/

#ifdef CONFIG_STACK_COLORATION
size_t riscv_stack_check(uintptr_t alloc, size_t size);
void loongarch_stack_color(void *stackbase, size_t nbytes);
#endif

#ifdef CONFIG_SMP
void riscv_cpu_boot(int cpu);
int riscv_pause_handler(int irq, void *c, void *arg);
#endif

/****************************************************************************
 * Name: riscv_mhartid
 *
 * Description:
 *   Context aware way to query hart id
 *
 * Returned Value:
 *   Hart id
 *
 ****************************************************************************/

uintptr_t riscv_mhartid(void);

/* If kernel runs in Supervisor mode, a system call trampoline is needed */

#ifdef CONFIG_BUILD_KERNEL
void *loongarch_perform_syscall(uintptr_t *regs);
#endif

/* Context switching via system calls ***************************************/

/* SYS call 1:
 *
 * void loongarch_fullcontextrestore(uintptr_t *restoreregs) noreturn_function;
 */

#define loongarch_fullcontextrestore(restoreregs) \
  sys_call1(SYS_restore_context, (uintptr_t)restoreregs)

/* SYS call 2:
 *
 * void loongarch_switchcontext(uintptr_t *saveregs, uintptr_t *restoreregs);
 */

#define loongarch_switchcontext(saveregs, restoreregs) \
  sys_call2(SYS_switch_context, (uintptr_t)saveregs, (uintptr_t)restoreregs)

#ifdef CONFIG_BUILD_KERNEL
/* SYS call 3:
 *
 * void riscv_syscall_return(void);
 */

#define riscv_syscall_return() sys_call0(SYS_syscall_return)

#endif /* CONFIG_BUILD_KERNEL */

#undef EXTERN
#ifdef __cplusplus
}
#endif
#endif /* __ASSEMBLY__ */

#endif /* __ARCH_LOONGARCH_SRC_COMMON_LOONGARCH_INTERNAL_H */
