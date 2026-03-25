
/****************************************************************************
 * libs/libc/machine/loongarch/common/arch_elf.c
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

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <inttypes.h>
#include <stdlib.h>
#include <errno.h>
#include <debug.h>
#include <assert.h>
#include <string.h>
#include <arch/elf.h>
#include <nuttx/elf.h>

/* 确保这些较新的 LoongArch ELF 重定位宏被定义 */
#ifndef R_LARCH_ADD6
#define R_LARCH_ADD6              105
#define R_LARCH_SUB6              106
#define R_LARCH_ADD_ULEB128       107
#define R_LARCH_SUB_ULEB128       108
#endif

#ifndef R_LARCH_ADD8
#define R_LARCH_ADD8              47
#define R_LARCH_ADD16             48
#define R_LARCH_SUB8              52
#define R_LARCH_SUB16             53
#endif

#ifndef R_LARCH_ADD32
#define R_LARCH_ADD32             50
#define R_LARCH_ADD64             51
#define R_LARCH_SUB32             55
#define R_LARCH_SUB64             56
#endif

#ifndef R_LARCH_B26
#define R_LARCH_B16               64
#define R_LARCH_B21               65
#define R_LARCH_B26               66
#define R_LARCH_PCALA_HI20        71
#define R_LARCH_PCALA_LO12        72
#define R_LARCH_RELAX             100
#define R_LARCH_ALIGN             102
#endif
#ifndef R_LARCH_32_PCREL
#define R_LARCH_32_PCREL          99
#define R_LARCH_64_PCREL          109
#endif
/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#define OPCODE_SW       0x23
#define OPCODE_LUI      0x37

#define RVI_OPCODE_MASK 0x7F

/* ELF32 and ELF64 definitions */

#ifdef CONFIG_LIBC_ARCH_ELF_64BIT
#  define ARCH_ELF_TYP_STR    "64"
#  define ARCH_ELF_CLASS      ELFCLASS64
#  define ARCH_ELF_RELTYPE    ELF64_R_TYPE
#else /* !CONFIG_LIBC_ARCH_ELF_64BIT */
#  define ARCH_ELF_TYP_STR    "32"
#  define ARCH_ELF_CLASS      ELFCLASS32
#  define ARCH_ELF_RELTYPE    ELF32_R_TYPE
#endif /* CONFIG_LIBC_ARCH_ELF_64BIT */

/****************************************************************************
 * Private Data Types
 ****************************************************************************/

struct rname_code_s
{
  const char *name;
  int type;
};

/****************************************************************************
 * Private Data
 ****************************************************************************/

static struct rname_code_s _rname_table[] =
{
  {"R_LARCH_32", R_LARCH_32},
  {"R_LARCH_64", R_LARCH_64},
  {"SOP_PUSH_PCREL", R_LARCH_SOP_PUSH_PCREL},
  {"SOP_PUSH_ABSOLUTE", R_LARCH_SOP_PUSH_ABSOLUTE},
  {"SOP_PUSH_GPREL", R_LARCH_SOP_PUSH_GPREL},
  {"SOP_PUSH_PLT_PCREL", R_LARCH_SOP_PUSH_PLT_PCREL},
  {"SOP_SUB", R_LARCH_SOP_SUB},
  {"SOP_SL", R_LARCH_SOP_SL},
  {"SOP_SR", R_LARCH_SOP_SR},
  {"SOP_ADD", R_LARCH_SOP_ADD},
  {"SOP_POP_32_S_10_12", R_LARCH_SOP_POP_32_S_10_12},
  {"SOP_POP_32_S_10_16_S2", R_LARCH_SOP_POP_32_S_10_16_S2},
  {"SOP_POP_32_S_5_20", R_LARCH_SOP_POP_32_S_5_20},
  {"SOP_POP_32_S_0_5_10_16_S2", R_LARCH_SOP_POP_32_S_0_5_10_16_S2},
  {"SOP_POP_32_S_0_10_10_16_S2", R_LARCH_SOP_POP_32_S_0_10_10_16_S2},
};

/****************************************************************************
 * Private Functions
 ****************************************************************************/

static const char *_get_rname(int type)
{
  int i = 0;

  for (i = 0; i < sizeof(_rname_table) / sizeof(struct rname_code_s); i++)
    {
      if (_rname_table[i].type == type)
        {
          return _rname_table[i].name;
        }
    }

  /* Not found in the table */

  return "?????";
}

/****************************************************************************
 * Name: _get_val, set_val, _add_val
 *
 * Description:
 *   These functions are used when relocating an instruction because we can
 *   not assume the instruction is word-aligned.
 *
 ****************************************************************************/
/*
static uint64_t _get_val(uint32_t *addr)
{
  uint64_t ret;
  ret = *addr | (*(addr + 1)) << 32;
  return ret;
}
*/

static uint64_t _get_val32(const uint32_t *addr)
{
  return (uint64_t)addr[0] | ((uint64_t)addr[1] << 32);
}

static uint64_t _get_val64(const uint64_t *addr)
{
  uint64_t v;
  memcpy(&v, addr, sizeof(v));
  return v;
}

static void _set_val64(uint64_t *addr, uint64_t val)
{
  *addr       = (val & 0xffffffffffffffffULL);

  /* NOTE: Ensure relocation before execution */

  asm volatile ("dbar 0");
}
static void _set_val32(uint32_t *addr, uint32_t val)
{
  *addr       = (val & 0xffffffff);

  /* NOTE: Ensure relocation before execution */

  asm volatile ("dbar 0");
}
// static void _add_val(uint16_t *addr, uint32_t val)
// {
//   uint32_t cur = _get_val(addr);
//   _set_val(addr, cur + val);
// }

/****************************************************************************
 * Name: _calc_imm
 *
 * Description:
 *   Given offset and obtain imm_hi (20bit) and imm_lo (12bit)
 *
 * Input Parameters:
 *   offset - signed 32bit
 *   imm_hi - signed 20bit
 *   imm_lo - signed 12bit
 *
 * Returned Value:
 *   none
 *
 ****************************************************************************/

// static void _calc_imm(long offset, long *imm_hi, long *imm_lo)
// {
//   long lo;
//   long hi = offset / 4096;
//   long r  = offset % 4096;

//   if (2047 < r)
//     {
//       hi++;
//     }
//   else if (r < -2048)
//     {
//       hi--;
//     }

//   lo = offset - (hi * 4096);

//   binfo("offset=%ld: hi=%ld lo=%ld\n",
//         offset, hi, lo);

//   ASSERT(-2048 <= lo && lo <= 2047);

//   *imm_lo = lo;
//   *imm_hi = hi;
// }

/****************************************************************************
 * Name: rela_stack_push
 *
 * Description:
 *   Push a value into rela_stack, which is used for LoongArch relocation
 *
 * Input Parameters:
 *   stack_value - The value to be pushed
 *   rela_stack - The stack
 *   rela_stack_top - Pointing to the top of the rela_stack
 *
 * Returned Value:
 *   0 on success, other values for failure
 *
 ****************************************************************************/

static int rela_stack_push(int64_t stack_value, int64_t *rela_stack, size_t *rela_stack_top)
{
	if (*rela_stack_top >= CONFIG_LOONGARCH_RELA_STACK_DEPTH)
		return -ENOEXEC;

	rela_stack[(*rela_stack_top)++] = stack_value;
	binfo("%s stack_value = 0x%llx\n", __func__, stack_value);

	return 0;
}

/****************************************************************************
 * Name: rela_stack_pop
 *
 * Description:
 *   Pop a value from rela_stack, which is used for LoongArch relocation
 *
 * Input Parameters:
 *   stack_value - The value poped from rela_stack_pop
 *   rela_stack - The stack
 *   rela_stack_top - Pointing to the top of the rela_stack
 *
 * Returned Value:
 *   0 on success, other values for failure
 *
 ****************************************************************************/
static int rela_stack_pop(int64_t *stack_value, int64_t *rela_stack, size_t *rela_stack_top)
{
	if (*rela_stack_top == 0)
		return -ENOEXEC;

	*stack_value = rela_stack[--(*rela_stack_top)];
	binfo("%s stack_value = 0x%llx\n", __func__, *stack_value);

	return 0;
}
/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: up_checkarch
 *
 * Description:
 *   Given the ELF header in 'hdr', verify that the ELF file is appropriate
 *   for the current, configured architecture.  Every architecture that uses
 *   the ELF loader must provide this function.
 *
 * Input Parameters:
 *   hdr - The ELF header read from the ELF file.
 *
 * Returned Value:
 *   True if the architecture supports this ELF file.
 *
 ****************************************************************************/

bool up_checkarch(const Elf_Ehdr *ehdr)
{
  /* Make sure it's an LoongArch executable */

  if (ehdr->e_machine != EM_LOONGARCH)
    {
      berr("ERROR: Not for EM_LOONGARCH: e_machine=%04x\n", ehdr->e_machine);
      return false;
    }

  /* Make sure that current objects are supported */

  if (ehdr->e_ident[EI_CLASS] != ARCH_ELF_CLASS)
    {
      berr("ERROR: Need " ARCH_ELF_TYP_STR "-bit "
           "objects: e_ident[EI_CLASS]=%02x\n",
           ehdr->e_ident[EI_CLASS]);
      return false;
    }

  /* Verify endian-ness */

#ifdef CONFIG_ENDIAN_BIG
  if (ehdr->e_ident[EI_DATA] != ELFDATA2MSB)
#else
  if (ehdr->e_ident[EI_DATA] != ELFDATA2LSB)
#endif
    {
      berr("ERROR: Wrong endian-ness: e_ident[EI_DATA]=%02x\n",
           ehdr->e_ident[EI_DATA]);
      return false;
    }

  /* Make sure the entry point address is properly aligned */

  if ((ehdr->e_entry & 1) != 0)
    {
      berr("ERROR: Entry point is not properly aligned: %08lx\n",
           ehdr->e_entry);
    }

  /* TODO:  Check ABI here. */

  return true;
}

/****************************************************************************
 * Name: up_relocate and up_relocateadd
 *
 * Description:
 *   Perform an architecture-specific ELF relocation.  Every architecture
 *   that uses the ELF loader must provide this function.
 *
 * Input Parameters:
 *   rel - The relocation type
 *   sym - The ELF symbol structure containing the fully resolved value.
 *         There are a few relocation types for a few architectures that do
 *         not require symbol information.  For those, this value will be
 *         NULL.  Implementations of these functions must be able to handle
 *         that case.
 *   addr - The address that requires the relocation.
 *
 * Returned Value:
 *   Zero (OK) if the relocation was successful.  Otherwise, a negated errno
 *   value indicating the cause of the relocation failure.
 *
 ****************************************************************************/

int up_relocate(const Elf_Rel *rel, const Elf_Sym *sym, uintptr_t addr)
{
  syslog(LOG_INFO,"Not implemented\n");
  return -ENOSYS;
}

int up_relocateadd(const Elf_Rela *rel, const Elf_Sym *sym,
                   uintptr_t addr, int64_t *rela_stack, size_t *rela_stack_top)
{
  unsigned int relotype;

  /* All relocations depend upon having valid symbol information */

  relotype = ARCH_ELF_RELTYPE(rel->r_info);
  binfo("relocation type:%u\n", relotype);

  // if (sym == NULL && relotype != R_LARCH_NONE)
  //   {
  //     sym->st_value = 0;
  //   }

  /* Do relocation based on relocation type */

  switch (relotype)
    {
    case 105: /* 105 */
      {
        /* 目标：将值累加到当前内存字节的低 6 位中，保留高 2 位不变 */
        uint64_t target = sym->st_value + rel->r_addend;
        uint8_t val = *(uint8_t *)addr;
        *(uint8_t *)addr = (val & 0xc0) | ((val + (uint8_t)target) & 0x3f);
      }
      break;

      case 106: /* 106 */
      {
        /* 目标：从当前内存字节的低 6 位中减去值 */
        uint64_t target = sym->st_value + rel->r_addend;
        uint8_t val = *(uint8_t *)addr;
        *(uint8_t *)addr = (val & 0xc0) | ((val - (uint8_t)target) & 0x3f);
      }
      break;

      case R_LARCH_ADD8: /* 47 */
      {
        uint8_t val = *(uint8_t *)addr;
        *(uint8_t *)addr = val + (uint8_t)(sym->st_value + rel->r_addend);
      }
      break;

      case R_LARCH_SUB8: /* 52 */
      {
        uint8_t val = *(uint8_t *)addr;
        *(uint8_t *)addr = val - (uint8_t)(sym->st_value + rel->r_addend);
      }
      break;

      case R_LARCH_ADD16: /* 48 */
      {
        uint16_t val = *(uint16_t *)addr;
        *(uint16_t *)addr = val + (uint16_t)(sym->st_value + rel->r_addend);
      }
      break;

      case R_LARCH_SUB16: /* 53 */
      {
        uint16_t val = *(uint16_t *)addr;
        *(uint16_t *)addr = val - (uint16_t)(sym->st_value + rel->r_addend);
      }
      break;

      case 107: /* 107 */
      case 108: /* 108 */
      {
        /* ULEB128 是变长编码，通常只在异常栈回溯 (.eh_frame) 中出现。
         * 在 RTOS 基础的 ELF 加载器中原地解析并修改变长编码非常复杂。
         * 除非你的 App 强依赖 C++ 的 try-catch 抛出异常，否则直接警告并忽略即可，
         * 这完全不影响基础 C 程序的正常执行。
         */
        bwarn("Warning: Ignored ULEB128 relocation %u at %p\n", relotype, (void *)addr);
      }
      break;
    case R_LARCH_ADD32: /* 50 */
      {
        /* 目标：将符号地址加到当前内存值上 */
        uint32_t val = *(uint32_t *)addr;
        *(uint32_t *)addr = val + (uint32_t)(sym->st_value + rel->r_addend);
      }
      break;

      case R_LARCH_SUB32: /* 55 */
      {
        /* 目标：从当前内存值中减去符号地址 */
        uint32_t val = *(uint32_t *)addr;
        *(uint32_t *)addr = val - (uint32_t)(sym->st_value + rel->r_addend);
      }
      break;

      case R_LARCH_ADD64: /* 51 */
      {
        /* 64 位版本的 ADD */
        uint64_t val = *(uint64_t *)addr;
        *(uint64_t *)addr = val + (uint64_t)(sym->st_value + rel->r_addend);
      }
      break;

      case R_LARCH_SUB64: /* 56 */
      {
        /* 64 位版本的 SUB */
        uint64_t val = *(uint64_t *)addr;
        *(uint64_t *)addr = val - (uint64_t)(sym->st_value + rel->r_addend);
      }
      break;
    case R_LARCH_32_PCREL: /* 99 */
      {
        /* 目标：填入一个 32 位的 PC 相对偏移量 */
        uint64_t target = sym->st_value + rel->r_addend;
        int64_t offset = (int64_t)target - (int64_t)addr;

        /* 检查 32 位有符号整数溢出 */
        if ((offset < -(int64_t)0x80000000) || (offset > (int64_t)0x7fffffff)) {
          berr("offset = 0x%llx overflow! dangerous R_LARCH_32_PCREL relocation\n", offset);
          return -ENOEXEC;
        }

        /* 直接将 32 位值写入目标地址 (数据填充，不用掩码) */
        *(uint32_t *)addr = (uint32_t)offset;
      }
      break;

      case R_LARCH_64_PCREL: /* 109 */
      {
        /* 目标：填入一个 64 位的 PC 相对偏移量 */
        uint64_t target = sym->st_value + rel->r_addend;
        int64_t offset = (int64_t)target - (int64_t)addr;

        /* 64位无需检查溢出，直接写入目标地址 */
        *(uint64_t *)addr = (uint64_t)offset;
      }
      break;
    case R_LARCH_B16: /* 64 */
      {
        /* 目标：填充 beq, bne 等指令的 16 位相对偏移 */
        uint64_t target = sym->st_value + rel->r_addend;
        int64_t offset = (int64_t)target - (int64_t)addr;

        /* 指令必须是 4 字节对齐的 */
        if (offset % 4) {
          berr("offset = 0x%llx unaligned! dangerous R_LARCH_B16 relocation\n", offset);
          return -ENOEXEC;
        }

        offset >>= 2; /* 转换为指令字偏移量 (除以 4) */

        /* 检查是否有 16 位有符号整数溢出 (表示 18 位的字节偏移范围) */
        if ((offset & ~(uint64_t)0x7fff) &&
            (offset & ~(uint64_t)0x7fff) != ~(uint64_t)0x7fff) {
          berr("offset = 0x%llx overflow! dangerous R_LARCH_B16 relocation\n", offset);
          return -ENOEXEC;
        }

        /* 将 16 位偏移值填入指令的 [25:10] 位 */
        *(uint32_t *)addr = (*(uint32_t *)addr & 0xfc0003ff) | ((offset & 0xffff) << 10);
      }
      break;

      case R_LARCH_B21: /* 65 */
      {
        /* 目标：填充 beqz, bnez 等指令的 21 位相对偏移 */
        uint64_t target = sym->st_value + rel->r_addend;
        int64_t offset = (int64_t)target - (int64_t)addr;

        /* 指令必须是 4 字节对齐的 */
        if (offset % 4) {
          berr("offset = 0x%llx unaligned! dangerous R_LARCH_B21 relocation\n", offset);
          return -ENOEXEC;
        }

        offset >>= 2; /* 转换为指令字偏移量 */

        /* 检查是否有 21 位有符号整数溢出 (表示 23 位的字节偏移范围) */
        if ((offset & ~(uint64_t)0xfffff) &&
            (offset & ~(uint64_t)0xfffff) != ~(uint64_t)0xfffff) {
          berr("offset = 0x%llx overflow! dangerous R_LARCH_B21 relocation\n", offset);
          return -ENOEXEC;
        }

        /* * LoongArch 的 21 位偏移被拆分存放在两个位置：
         * 指令的 [4:0]   存放 offset 的 [4:0] 
         * 指令的 [25:10] 存放 offset 的 [20:5]
         */
        *(uint32_t *)addr = (*(uint32_t *)addr & 0xfc0003e0) 
                            | (offset & 0x1f) 
                            | (((offset >> 5) & 0xffff) << 10);
      }
      break;
    case R_LARCH_PCALA_HI20: /* 71 */
      {
        /* 目标：填充 pcalau12i 指令的高 20 位立即数
         * 因为后续的 LO12 指令(如 addi.d)的 12位立即数是有符号的，
         * 如果低 12 位 >= 0x800，会被当成负数减法，所以高位页地址需要先 +0x800 进行进位补偿。
         */
        uint64_t target = sym->st_value + rel->r_addend;
        uint64_t pc = addr;
        int64_t offset = ((target + 0x800) & ~0xfffULL) - (pc & ~0xfffULL);
        int32_t imm20 = offset >> 12;
        
        /* pcalau12i 指令的 20 位立即数占据 [24:5] 位 */
        *(uint32_t *)addr = (*(uint32_t *)addr & 0xfe00001f) | ((imm20 & 0xfffff) << 5);
      }
      break;

      case R_LARCH_PCALA_LO12: /* 72 */
      {
        /* 目标：填充 addi.w/d, ld.w/d 等指令的低 12 位立即数 */
        uint64_t target = sym->st_value + rel->r_addend;
        
        /* 12位立即数占据指令的 [21:10] 位 */
        *(uint32_t *)addr = (*(uint32_t *)addr & 0xffc003ff) | ((target & 0xfff) << 10);
      }
      break;

      case R_LARCH_B26: /* 66 */
      {
        /* 目标：填充 b 或 bl 无条件跳转指令的 26 位相对偏移 */
        uint64_t target = sym->st_value + rel->r_addend;
        int64_t offset = target - addr;
        
        /* 指令字 4 字节对齐，偏移量右移 2 位 */
        offset >>= 2;
        
        /* LoongArch 的 26位跳转立即数编码很奇特：
         * 低 16 位放在指令的 [25:10]，高 10 位放在指令的 [9:0] 
         */
        uint32_t imm16 = offset & 0xffff;
        uint32_t imm10 = (offset >> 16) & 0x3ff;
        *(uint32_t *)addr = (*(uint32_t *)addr & 0xfc000000) | (imm16 << 10) | imm10;
      }
      break;

      case R_LARCH_RELAX: /* 100 */
      case R_LARCH_ALIGN: /* 102 */
      {
        /* 这些是编译器留给静态链接器做代码体积优化的（Linker Relaxation），
         * 对于我们 OS 动态加载 ELF 来说，什么都不用做，直接忽略即可。
         */
      }
      break;
      case R_LARCH_32:
      {
        binfo("%s at %08" PRIxPTR " [%08" PRIx32 "] "
              "to sym=%p st_value=%08lx\n",
              _get_rname(relotype),
              addr, _get_val32((uint32_t *)addr),
              sym, sym->st_value);
        _set_val32((uint32_t *)addr, (uint32_t)(sym->st_value + rel->r_addend));
      }
      break;

      case R_LARCH_64:
      {
        binfo("%s at %08" PRIxPTR " [%08" PRIx32 "] "
              "to sym=%p st_value=%08lx\n",
              _get_rname(relotype),
              addr, _get_val64((uint64_t *)addr),
              sym, sym->st_value);
        _set_val64((uint64_t *)addr, (uint64_t)(sym->st_value + rel->r_addend));
      }
      break;

      case R_LARCH_SOP_PUSH_PCREL:
      {
        binfo("%s at %08" PRIxPTR " [%08" PRIx32 "] "
              "to sym=%p st_value=%08lx\n",
              _get_rname(relotype),
              addr, _get_val64((uint64_t *)addr),
              sym, sym->st_value);

        rela_stack_push((long)sym->st_value + (long)rel->r_addend - (long)addr, rela_stack, rela_stack_top);
      }
      break;
      case R_LARCH_SOP_PUSH_ABSOLUTE:
      {
        binfo("%s at %08" PRIxPTR " [%08" PRIx32 "] "
              "to sym=%p st_value=unknown\n",
              _get_rname(relotype),
              addr, _get_val64((uint64_t *)addr),
              0);
        
        // rela_stack_push(0 + (long)rel->r_addend, rela_stack, rela_stack_top);
        // rela_stack_push((long)sym->st_value +(long)rel->r_addend, rela_stack, rela_stack_top);
        if(sym){
          rela_stack_push((long)sym->st_value +(long)rel->r_addend, rela_stack, rela_stack_top);
          bwarn("This condition never encountered so far!\n");
        }else{
          rela_stack_push(0 + (long)rel->r_addend, rela_stack, rela_stack_top);          
        }
      }
      break;

      case R_LARCH_SOP_PUSH_GPREL:
      break;

      case R_LARCH_SOP_PUSH_PLT_PCREL:
      {
        binfo("%s at %08" PRIxPTR " [%08" PRIx32 "] "
              "to sym=%p st_value=%08lx\n",
              _get_rname(relotype),
              addr, _get_val64((uint64_t *)addr),
              sym, sym->st_value);

        rela_stack_push((long)sym->st_value + (long)rel->r_addend - (long)addr, rela_stack, rela_stack_top);
      }
      break;

      case R_LARCH_SOP_SUB:
      {
        binfo("%s at %08" PRIxPTR " [%08" PRIx32 "] "
              "to sym=%p st_value=unknown\n",
              _get_rname(relotype),
              addr, _get_val64((uint64_t *)addr),
              0);

        int err = 0;
        int64_t opr1, opr2;

        err = rela_stack_pop(&opr2, rela_stack, rela_stack_top);
        if (err)
          return err;
        err = rela_stack_pop(&opr1, rela_stack, rela_stack_top);
        if (err)
          return err;
        err = rela_stack_push(opr1 - opr2, rela_stack, rela_stack_top);
        if (err)
          return err;
      }
      break;

      case R_LARCH_SOP_SL:
      {
        binfo("%s at %08" PRIxPTR " [%08" PRIx32 "] "
              "to sym=%p st_value=unknown\n",
              _get_rname(relotype),
              addr, _get_val64((uint64_t *)addr),
              0);

        int err = 0;
        int64_t opr1, opr2;

        err = rela_stack_pop(&opr2, rela_stack, rela_stack_top);
        if (err)
          return err;
        err = rela_stack_pop(&opr1, rela_stack, rela_stack_top);
        if (err)
          return err;
        err = rela_stack_push(opr1 << opr2, rela_stack, rela_stack_top);
        if (err)
          return err;
      }
      break;

      case R_LARCH_SOP_SR:
      {
        binfo("%s at %08" PRIxPTR " [%08" PRIx32 "] "
              "to sym=%p st_value=unknown\n",
              _get_rname(relotype),
              addr, _get_val64((uint64_t *)addr),
              0);
        int err = 0;
        int64_t opr1, opr2;

        err = rela_stack_pop(&opr2, rela_stack, rela_stack_top);
        if (err)
          return err;
        err = rela_stack_pop(&opr1, rela_stack, rela_stack_top);
        if (err)
          return err;
        err = rela_stack_push(opr1 >> opr2, rela_stack, rela_stack_top);
        if (err)
          return err;
      }
      break;

      case R_LARCH_SOP_ADD:
      {
        binfo("%s at %08" PRIxPTR " [%08" PRIx32 "] "
              "to sym=%p st_value=unknown\n",
              _get_rname(relotype),
              addr, _get_val64((uint64_t *)addr),
              0);
        int err = 0;
        int64_t opr1, opr2;

        err = rela_stack_pop(&opr2, rela_stack, rela_stack_top);
        if (err)
          return err;
        err = rela_stack_pop(&opr1, rela_stack, rela_stack_top);
        if (err)
          return err;
        err = rela_stack_push(opr1 + opr2, rela_stack, rela_stack_top);
        if (err)
          return err;
      }
      break;

      case R_LARCH_SOP_POP_32_S_10_12:
      {
        binfo("%s at %08" PRIxPTR " [%08" PRIx32 "] "
              "to sym=%p st_value=unknown\n",
              _get_rname(relotype),
              addr, _get_val64((uint64_t *)addr),
              0);

        int err = 0;
        int64_t opr1;

        err = rela_stack_pop(&opr1, rela_stack, rela_stack_top);
        if (err)
          return err;
        
        	/* check 12-bit signed */
        if ((opr1 & ~(uint64_t)0x7ff) &&
            (opr1 & ~(uint64_t)0x7ff) != ~(uint64_t)0x7ff) {
          berr("opr1 = 0x%llx overflow! dangerous %s relocation\n", opr1, __func__);
          return -ENOEXEC;
        }

        /* (*(uint32_t *) PC) [21 ... 10] = opr [11 ... 0] */
        *(uint32_t *)addr = (*(uint32_t *)addr & (~(uint32_t)0x3ffc00)) | ((opr1 & 0xfff) << 10);
      }
      break;

      case R_LARCH_SOP_POP_32_S_10_16_S2:
      {
        binfo("%s at %08" PRIxPTR " [%08" PRIx32 "] "
              "to sym=%p st_value=unknown\n",
              _get_rname(relotype),
              addr, _get_val64((uint64_t *)addr),
              0);
        
        int err = 0;
        int64_t opr1;

        err = rela_stack_pop(&opr1, rela_stack, rela_stack_top);
        if (err)
          return err;

        /* check 4-aligned */
        if (opr1 % 4) {
          berr("opr1 = 0x%llx unaligned! dangerous %s relocation\n",
            opr1, __func__);
          return -ENOEXEC;
        }

        opr1 >>= 2;
        /* check 18-bit signed */
        if ((opr1 & ~(uint64_t)0x7fff) &&
            (opr1 & ~(uint64_t)0x7fff) != ~(uint64_t)0x7fff) {
          berr("opr1 = 0x%llx overflow! dangerous %s relocation\n",
            opr1, __func__);
          return -ENOEXEC;
        }

        /* (*(uint32_t *) PC) [25 ... 10] = opr [17 ... 2] */
        *(uint32_t *)addr = (*(uint32_t *)addr & 0xfc0003ff) | ((opr1 & 0xffff) << 10);

      }
      break;

      case R_LARCH_SOP_POP_32_S_5_20:
      {
        binfo("%s at %08" PRIxPTR " [%08" PRIx32 "] "
              "to sym=%p st_value=unknown\n",
              _get_rname(relotype),
              addr, _get_val64((uint64_t *)addr),
              0);
        int err = 0;
        int64_t opr1;

        err = rela_stack_pop(&opr1, rela_stack, rela_stack_top);
        if (err)
          return err;

        /* check 20-bit signed */
        if ((opr1 & ~(uint64_t)0x7ffff) &&
            (opr1 & ~(uint64_t)0x7ffff) != ~(uint64_t)0x7ffff) {
          berr("opr1 = 0x%llx overflow! dangerous %s relocation\n",
            opr1, __func__);
          return -ENOEXEC;
        }

        /* (*(uint32_t *) PC) [24 ... 5] = opr [19 ... 0] */
        *(uint32_t *)addr = (*(uint32_t *)addr & (~(uint32_t)0x1ffffe0)) | ((opr1 & 0xfffff) << 5);
      }
      break;

      case R_LARCH_SOP_POP_32_S_0_5_10_16_S2:
      {
        binfo("%s at %08" PRIxPTR " [%08" PRIx32 "] "
              "to sym=%p st_value=unknown\n",
              _get_rname(relotype),
              addr, _get_val64((uint64_t *)addr),
              0);
        int err = 0;
        int64_t opr1;

        err = rela_stack_pop(&opr1, rela_stack, rela_stack_top);
        if (err)
          return err;

        /* check 4-aligned */
        if (opr1 % 4) {
          berr("opr1 = 0x%llx unaligned! dangerous %s relocation\n",
            opr1, __func__);
          return -ENOEXEC;
        }

        opr1 >>= 2;
        /* check 23-bit signed */
        if ((opr1 & ~(uint64_t)0xfffff) &&
            (opr1 & ~(uint64_t)0xfffff) != ~(uint64_t)0xfffff) {
          berr("opr1 = 0x%llx overflow! dangerous %s relocation\n",
            opr1, __func__);
          return -ENOEXEC;
        }

        /*
        * (*(uint32_t *) PC) [4 ... 0] = opr [22 ... 18]
        * (*(uint32_t *) PC) [25 ... 10] = opr [17 ... 2]
        */
        *(uint32_t *)addr = (*(uint32_t *)addr & 0xfc0003e0)
            | ((opr1 & 0x1f0000) >> 16) | ((opr1 & 0xffff) << 10);
      }
      break;

      case R_LARCH_SOP_POP_32_S_0_10_10_16_S2:
      {
        binfo("%s at %08" PRIxPTR " [%08" PRIx32 "] "
              "to sym=%p st_value=unknown\n",
              _get_rname(relotype),
              addr, _get_val64((uint64_t *)addr),
              0);

        int err = 0;
        int64_t opr1;

        err = rela_stack_pop(&opr1, rela_stack, rela_stack_top);
        if (err)
          return err;

        /* check 4-aligned */
        if (opr1 % 4) {
          berr("opr1 = 0x%llx unaligned! dangerous %s relocation\n",
            opr1, __func__);
          return -ENOEXEC;
        }

        opr1 >>= 2;
        /* check 28-bit signed */
        if ((opr1 & ~(uint64_t)0x1ffffff) &&
            (opr1 & ~(uint64_t)0x1ffffff) != ~(uint64_t)0x1ffffff) {
          berr("opr1 = 0x%llx overflow! dangerous %s relocation\n",
            opr1, __func__);
          return -ENOEXEC;
        }

        /*
        * (*(uint32_t *) PC) [9 ... 0] = opr [27 ... 18]
        * (*(uint32_t *) PC) [25 ... 10] = opr [17 ... 2]
        */
        *(uint32_t *)addr = (*(uint32_t *)addr & 0xfc000000)
            | ((opr1 & 0x3ff0000) >> 16) | ((opr1 & 0xffff) << 10);
      }
      break;
      default:
        syslog(LOG_INFO,"ERROR: Unsupported relocation: %ld\n",
             ARCH_ELF_RELTYPE(rel->r_info));
        ASSERT(false);
        return -EINVAL;
    }

  return OK;
}
