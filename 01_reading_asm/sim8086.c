#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

typedef unsigned char u8;
typedef signed char i8;

typedef unsigned short u16;

typedef unsigned int u32;
typedef int i32;

typedef bool bit;

void print_usage() { printf("usage: ./sim8086 <16-BIT x86 BINARY>\n"); }

typedef enum Reg {
  // W bit = 0
  AL = 0,
  CL = 1,
  DL = 2,
  BL = 3,
  AH = 4,
  CH = 5,
  DH = 6,
  BH = 7,

  // W bit = 1
  AX = 8,
  CX = 9,
  DX = 10,
  BX = 11,
  SP = 12, // Stack Pointer
  BP = 13, // Base Pointer
  SI = 14, // Source Index
  DI = 15, // Dest. Index
} Reg;

Reg get_reg_value(u8 reg_raw, bit w) {
  { // assertions
    assert(reg_raw >= AL && "reg is too small");
    assert(reg_raw <= BH && "reg is too big");
    assert((w == 0 || w == 1) && "w is not 0 or 1");
  }
  return (Reg)(reg_raw + (w << 3));
}

const char *get_reg_name(Reg reg) {
  switch (reg) {
  case AL:
    return "al";
  case CL:
    return "cl";
  case DL:
    return "dl";
  case BL:
    return "bl";
  case AH:
    return "ah";
  case CH:
    return "ch";
  case DH:
    return "dh";
  case BH:
    return "bh";
  case AX:
    return "ax";
  case CX:
    return "cx";
  case DX:
    return "dx";
  case BX:
    return "bx";
  case SP:
    return "sp";
  case BP:
    return "bp";
  case SI:
    return "si";
  case DI:
    return "di";
  }
  return "<INVALID_REGISTER>";
}

typedef struct RegMemFieldInfo {
  const char *str;
  bool is_reg;
  bool direct_address;
  u8 disp_bytes;
} RegMemFieldInfo;

RegMemFieldInfo decode_reg_mem_field(u8 mod, u8 r_m, bit w) {
  RegMemFieldInfo result = {
      .is_reg = false,
      .disp_bytes = 0,
      .direct_address = false,
  };

  if (mod == 0b11) {
    result.str = get_reg_name(get_reg_value(r_m, w));
    result.is_reg = true;
    return result;
  }

  if (mod == 0b00 && r_m == 0b110) {
    result.str = "";
    result.disp_bytes = 2;
    result.direct_address = true;
    return result;
  }

  const char *e_addr_bases[] = {"bx + si", "bx + di", "bp + si", "bp + di",
                                "si",      "di",      "bp",      "bx"};
  result.str = e_addr_bases[r_m];
  result.disp_bytes = mod;
  return result;
}

i32 get_next_byte_or_eof(FILE *fp, u32 *byte_index) {
  i32 next_byte = fgetc(fp);
  if (next_byte != EOF) {
    fprintf(stderr, "byte %2u: 0b%08b (%#x, %d)\n", (*byte_index)++,
            (u8)next_byte, (u8)next_byte, next_byte);
  }
  return next_byte;
}

u8 get_next_byte(FILE *fp, u32 *byte_index, const char *decode_desc) {
  assert((decode_desc != NULL) && "null string passed to get_next_byte");
  i32 next_byte = get_next_byte_or_eof(fp, byte_index);
  if (next_byte == EOF) {
    fprintf(stderr, "Unexpected EOF while decoding %s. \nExiting.\n",
            decode_desc);
    exit(1);
  }
  return (u8)next_byte;
}

u16 get_next_word(FILE *fp, u32 *byte_index, const char *decode_desc) {
  u16 result = get_next_byte(fp, byte_index, decode_desc);
  result += ((u16)(get_next_byte(fp, byte_index, decode_desc))) << 8;
  return result;
}

void decode_mov(FILE *fp, u8 curr_byte, u32 *byte_index) {
  bit d, w;
  u8 mod, reg_raw, r_m;
  Reg reg;
  const char *reg_str;
  RegMemFieldInfo r_m_encoding;
  u8 immediate_bytes = 0;

  if (curr_byte >= 0x88 && curr_byte <= 0x8B) {
    // mod reg r/m:
    //    reg/mem -> reg
    // or reg     -> reg/mem
    immediate_bytes = 0;
    d = (curr_byte & 0b10) >> 1;
    w = curr_byte & 0b01;
    fprintf(stderr, "\td: %b, w: %b\n", d, w);
  } else if (curr_byte >= 0xC6 && curr_byte <= 0xC7) {
    // mod 000 r/m:
    //    imm -> mem
    //
    // NOTE: "mod" and "r/m" suggest this could operate on registers, but in
    // practice, there is a shorter instruction encoding for that so this
    // opcode only moves into memory.
    w = curr_byte & 0b01;
    fprintf(stderr, "\tw: %b\n", w);
    immediate_bytes = (u8)w + 1;
  }

  const char *decode_desc = "reg -> reg MOV";
  curr_byte = get_next_byte(fp, byte_index, decode_desc);

  // Second byte: | MOD (2 bits) | REG (3 bits) | R/M (3 bits) |
  mod = (u8)(curr_byte & 0b11000000) >> 6;
  reg_raw = (u8)(curr_byte & 0b00111000) >> 3;
  r_m = (u8)(curr_byte & 0b00000111);
  { // assertions
    assert((mod <= 0b11) && "mod is bigger than 2 bits");
    assert((reg_raw <= 0b111) && "reg is bigger than 3 bits");
    assert((r_m <= 0b111) && "r/m is bigger than 3 bits");
  }

  reg = get_reg_value(reg_raw, w);
  reg_str = get_reg_name(reg);

  fprintf(stderr, "\tmod: %02b (%#x), reg: %03b (%#x, %s), r/m: %03b (%#x)\n",
          mod, mod, reg_raw, reg_raw, reg_str, r_m, r_m);

  r_m_encoding = decode_reg_mem_field(mod, r_m, w);

  if (r_m_encoding.is_reg) {
    // if D is 1 then REG is the destination, otherwise it is the source
    if (d) {
      printf("mov %s, %s\n", reg_str, r_m_encoding.str);
    } else {
      printf("mov %s, %s\n", r_m_encoding.str, reg_str);
    }
    return;
  }

  const char *decode_descriptions[] = {
      "mem (direct addr) -> reg MOV",   "reg -> mem (direct addr) MOV",
      "mem (+ 8-bit disp) -> reg MOV",  "reg -> mem (+ 8-bit disp) MOV",
      "mem (+ 16-bit disp) -> reg MOV", "reg -> mem (+ 16-bit disp) MOV",
  };

  u16 disp = 0;
  if (r_m_encoding.disp_bytes == 1) {
    u8 disp_lo = get_next_byte(fp, byte_index, decode_descriptions[mod + d]);
    disp = (u16)((i8)disp_lo); // sign extend to 16 bits: use (i8) to get sign
  } else if (r_m_encoding.disp_bytes == 2) {
    disp = get_next_word(fp, byte_index, decode_descriptions[mod + d]);
  }

  char eaddr_str[32];
  if ((r_m_encoding.disp_bytes == 0) ||
      ((r_m_encoding.disp_bytes == 1) && (disp == 0))) {
    snprintf(eaddr_str, 31, "[%s]", r_m_encoding.str);
  } else if (r_m_encoding.direct_address) {
    snprintf(eaddr_str, 31, "[%hu]", disp);
  } else {
    snprintf(eaddr_str, 31, "[%s + %hu]", r_m_encoding.str, disp);
  }

  if (immediate_bytes == 0) {
    if (d) {
      printf("mov %s, %s\n", reg_str, eaddr_str);
    } else {
      printf("mov %s, %s\n", eaddr_str, reg_str);
    }
    return;
  }

  u16 immediate = 0;
  const char *size_str;

  switch (immediate_bytes) {
  case 1:
    immediate = (u16)get_next_byte(fp, byte_index, "imm8 -> mem MOV");
    size_str = "byte";
    break;
  case 2:
    immediate = get_next_word(fp, byte_index, "imm16 -> mem MOV");
    size_str = "word";
    break;
  }

  printf("mov %s, %s %hu\n", eaddr_str, size_str, immediate);
  return;
}

void decode_mov_imm_to_reg(FILE *fp, u8 curr_byte, u32 *byte_index) {
  // First byte: 1011W | REG (3 bits)
  bit w = (curr_byte & 0b1000) >> 3;
  u8 reg_raw = (u8)(curr_byte & 0b0111);

  Reg reg = get_reg_value(reg_raw, w);
  const char *reg_str = get_reg_name(reg);
  fprintf(stderr, "\tw: %b, reg: %03b (%#x, %s)\n", w, reg_raw, reg_raw,
          reg_str);

  u16 immediate = 0;
  if (w == 0) {
    immediate = (u16)get_next_byte(fp, byte_index, "imm8 -> reg MOV");
  } else if (w == 1) {
    immediate = get_next_word(fp, byte_index, "imm16 -> reg MOV");
  }

  printf("mov %s, %hu\n", reg_str, immediate);

  return;
}

void decode_mov_between_mem_and_acc(FILE *fp, u8 curr_byte, u32 *byte_index) {
  bool acc_to_mem = (curr_byte & 0b10) >> 1;
  bit w = curr_byte & 0b01;

  const char *acc = w ? "ax" : "al";
  const char *decode_descriptions[] = {"mem -> acc MOV", "acc -> mem MOV"};
  const char *decode_desc = decode_descriptions[acc_to_mem];

  u16 addr = 0;
  if (w == 0) {
    addr = (u16)get_next_byte(fp, byte_index, decode_desc);
  } else if (w == 1) {
    addr = get_next_word(fp, byte_index, decode_desc);
  }

  if (acc_to_mem) {
    printf("mov [%hu], %s\n", addr, acc);
  } else {
    printf("mov %s, [%hu]\n", acc, addr);
  }

  return;
}

i32 main(int arg_count, char *args[]) {
  if (arg_count < 2) {
    print_usage();
    return 1;
  }

  char *bin_filename = args[1];
  fprintf(stderr, "Decoding %s ...\n", bin_filename);

  FILE *fp;
  fp = fopen(bin_filename, "rb");
  if (fp == NULL) {
    perror("Failed to open binary file");
    return 1;
  }

  printf("bits 16\n\n");

  // Decoding approach (approx):
  //  - decode first byte to determine opcode, whether we have a second byte,
  //    and how to read the second byte
  //  - decode the second byte to determine instruction or know how to decode
  //    further bytes
  //  - decode remaining bytes

  i32 curr_byte_or_eof;
  u8 curr_byte;
  u32 byte_index = 0;
  i32 exit_status = 0;

  while ((curr_byte_or_eof = get_next_byte_or_eof(fp, &byte_index)) != EOF) {
    curr_byte = (u8)curr_byte_or_eof;

    // LOOP INVARIANT:
    //  - Top of loop always starts at a new instruction.

    if ((curr_byte >= 0x88 && curr_byte <= 0x8B) ||
        (curr_byte >= 0xC6 && curr_byte <= 0xC7)) {
      decode_mov(fp, curr_byte, &byte_index);
    } else if (curr_byte >= 0xB0 && curr_byte <= 0xBF) {
      decode_mov_imm_to_reg(fp, curr_byte, &byte_index);
    } else if (curr_byte >= 0xA0 && curr_byte <= 0xA3) {
      decode_mov_between_mem_and_acc(fp, curr_byte, &byte_index);
    } else {
      fprintf(stderr, "Unrecognised instruction\nExiting.\n");
      exit_status = 1;
      break;
    }
  }

  if (fp) {
    fclose(fp);
  }
  return exit_status;
}
