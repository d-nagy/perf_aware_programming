#include <assert.h>
#include <stdio.h>

typedef unsigned char u8;
typedef unsigned short u16;
typedef int i32;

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

Reg get_reg_value(i32 reg_raw, i32 w) {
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

/// Get the next byte from the provided file or EOF, and print debug info
/// to stderr if not EOF.
i32 get_next_byte(FILE *fp, i32 *byte_index) {
  i32 next_byte = fgetc(fp);
  if (next_byte != EOF) {
    fprintf(stderr, "byte %2d: 0b%08b (%#x)\n", (*byte_index)++, next_byte,
            next_byte);
  }
  return next_byte;
}

typedef struct DecodeStatus {
  i32 status_code;
  const char *msg;
} DecodeStatus;

DecodeStatus decode_mov_reg_or_mem_to_or_from_reg(FILE *fp, i32 curr_byte,
                                                  i32 *byte_index) {
  // First byte: 100010DW
  i32 d = (curr_byte & 0b10) >> 1;
  i32 w = curr_byte & 0b01;
  { // assertions
    assert((d == 0 || d == 1) && "d is not 0 or 1");
    assert((w == 0 || w == 1) && "w is not 0 or 1");
  }
  fprintf(stderr, "\td: %b, w: %b\n", d, w);

  if ((curr_byte = get_next_byte(fp, byte_index)) == EOF) {
    return (DecodeStatus){
        1, "Reached EOF unexpectedly while decoding reg -> reg MOV."};
  }

  // Second byte: | MOD (2 bits) | REG (3 bits) | R/M (3 bits) |
  i32 mod = (curr_byte & 0b11000000) >> 6;
  i32 reg_raw = (curr_byte & 0b00111000) >> 3;
  i32 r_m = curr_byte & 0b00000111;
  { // assertions
    assert((mod >= 0) && "mod is negative");
    assert((mod <= 0b11) && "mod is bigger than 2 bits");
    assert((reg_raw >= 0) && "reg is negative");
    assert((reg_raw <= 0b111) && "reg is bigger than 3 bits");
    assert((r_m >= 0) && "r/m is negative");
    assert((r_m <= 0b111) && "r/m is bigger than 3 bits");
  }

  Reg reg = get_reg_value(reg_raw, w);
  const char *reg_str = get_reg_name(reg);

  fprintf(stderr, "\tmod: %02b (%#x), reg: %03b (%#x, %s), r/m: %03b (%#x)\n",
          mod, mod, reg_raw, reg_raw, reg_str, r_m, r_m);

  // MOD determines whether its a reg -> reg move or a move between a
  // register and memory
  if (mod == 0b11) {
    // reg->reg
    // if D is 0 then REG is the source, otherwise it is the destination
    Reg source, dest;
    Reg r_m_reg = get_reg_value(r_m, w);
    if (d) {
      source = r_m_reg;
      dest = reg;
    } else {
      source = reg;
      dest = r_m_reg;
    }
    printf("mov %s, %s\n", get_reg_name(dest), get_reg_name(source));
    return (DecodeStatus){0, NULL};
  }

  // If a memory address is involved, we need to look at both R/M and MOD to
  // figure out what to do.
  const char *e_addr_bases[] = {"bx + si", "bx + di", "bp + si", "bp + di",
                                "si",      "di",      "bp",      "bx"};
  const char *e_addr_base = e_addr_bases[r_m];
  fprintf(stderr, "\teffective address base: %s\n", e_addr_base);

  if (mod == 0 && r_m != 0b110) {
    // no displacement
    if (d) {
      printf("mov %s, [%s]\n", reg_str, e_addr_base);
    } else {
      printf("mov [%s], %s\n", e_addr_base, reg_str);
    }
    return (DecodeStatus){0, NULL};
  }

  const char *unexpected_eof_msgs[] = {
      "Reached EOF unexpectedly while decoding mem (direct addr.) -> reg MOV.",
      "Reached EOF unexpectedly while decoding reg -> mem (direct addr.) MOV.",
      "Reached EOF unexpectedly while decoding mem (+ 8-bit disp.) -> reg MOV.",
      "Reached EOF unexpectedly while decoding reg -> mem (+ 8-bit disp.) MOV.",
      "Reached EOF unexpectedly while decoding mem (+ 16-bit disp.) -> reg "
      "MOV.",
      "Reached EOF unexpectedly while decoding reg -> mem (+ 16-bit disp.) "
      "MOV.",
  };

  // Now we need to read at least one more byte
  if ((curr_byte = get_next_byte(fp, byte_index)) == EOF) {
    const char *err_msg = unexpected_eof_msgs[mod + d];
    return (DecodeStatus){1, err_msg};
  }
  u8 disp_lo = (u8)(curr_byte & 0xFF);

  if (mod == 1) {
    // 8-bit displacement
    if (disp_lo > 0) {
      if (d) {
        printf("mov %s, [%s + %hhu]\n", reg_str, e_addr_base, disp_lo);
      } else {
        printf("mov [%s + %hhu], %s\n", e_addr_base, disp_lo, reg_str);
      }
    } else { // this is for the case of R/M = 110 (BP)
      if (d) {
        printf("mov %s, [%s]\n", reg_str, e_addr_base);
      } else {
        printf("mov [%s], %s\n", e_addr_base, reg_str);
      }
    }
    return (DecodeStatus){0, NULL};
  }

  if ((curr_byte = get_next_byte(fp, byte_index)) == EOF) {
    const char *err_msg = unexpected_eof_msgs[mod + d];
    return (DecodeStatus){1, err_msg};
  }
  u16 disp = (u16)((curr_byte << 8) + disp_lo);

  if (mod == 0) {
    // special case where R/M = 110 so we use direct memory addressing
    assert((r_m == 0b110) && "r/m not 0b110, should have returned earlier");
    if (d) {
      printf("mov %s, [%hu]\n", reg_str, disp);
    } else {
      printf("mov [%hu], %s\n", disp, reg_str);
    }
  } else {
    assert((mod == 2) && "mod not 0b11, should have returned earlier");
    if (d) {
      printf("mov %s, [%s + %hu]\n", reg_str, e_addr_base, disp);
    } else {
      printf("mov [%s + %hu], %s\n", e_addr_base, disp, reg_str);
    }
  }

  return (DecodeStatus){0, NULL};
}

DecodeStatus decode_mov_imm_to_reg(FILE *fp, i32 curr_byte, i32 *byte_index) {
  // First byte: 1011W | REG (3 bits)
  i32 w = (curr_byte & 0b1000) >> 3;
  i32 reg_raw = (curr_byte & 0b0111);

  Reg reg = get_reg_value(reg_raw, w);
  const char *reg_str = get_reg_name(reg);
  fprintf(stderr, "\tw: %b, reg: %03b (%#x, %s)\n", w, reg_raw, reg_raw,
          reg_str);

  if ((curr_byte = get_next_byte(fp, byte_index)) == EOF) {
    return (DecodeStatus){
        1, "Reached EOF unexpectedly while decoding immediate -> reg MOV."};
  }
  u8 imm_lo = (u8)(curr_byte & 0xFF);

  // If w = 0 we are loading into an 8-bit register, so the second byte is the
  // last byte to decode and represents the 8-bit immediate value.
  if (!w) {
    printf("mov %s, %hhu\n", reg_str, imm_lo);
    return (DecodeStatus){0, NULL};
  }

  // If w = 1 we are loading into a 16-bit register, so there are two more bytes
  // to decode: first the lower 8 bits of the 16-bit immediate value, then the
  // upper 8 bits.
  if ((curr_byte = get_next_byte(fp, byte_index)) == EOF) {
    return (DecodeStatus){
        1, "Reached EOF unexpectedly while decoding immediate -> reg MOV."};
  }
  u16 imm = (u16)((curr_byte << 8) + imm_lo);
  printf("mov %s, %hu\n", reg_str, imm);

  return (DecodeStatus){0, NULL};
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
  //
  //  First we are just implementing decoding of register -> register MOV.

  i32 curr_byte;
  i32 byte_index = 0;
  DecodeStatus decode_status;

  while ((curr_byte = get_next_byte(fp, &byte_index)) != EOF) {
    // LOOP INVARIANT:
    //  - Top of loop always starts at a new instruction.

    // matches reg -> reg mov
    if (curr_byte >= 0b10001000 && curr_byte <= 0b10001011) {
      decode_status =
          decode_mov_reg_or_mem_to_or_from_reg(fp, curr_byte, &byte_index);
    } else if (curr_byte >= 0b10110000 && curr_byte <= 0b10111111) {
      decode_status = decode_mov_imm_to_reg(fp, curr_byte, &byte_index);
    } else {
      decode_status.msg = "Unrecognised instruction.";
      decode_status.status_code = 1;
    }

    if (decode_status.status_code != 0) {
      fprintf(stderr, "Decoding failure: %s\nExiting.\n", decode_status.msg);
      break;
    }
  }

  if (fp) {
    fclose(fp);
  }
  return decode_status.status_code;
}
