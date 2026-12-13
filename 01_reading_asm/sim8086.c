#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

typedef unsigned char u8;
typedef signed char i8;

typedef unsigned short u16;
typedef short i16;

typedef unsigned int u32;
typedef int i32;

typedef unsigned long u64;

typedef bool bit;

void print_usage() { printf("usage: ./sim8086 <16-BIT x86 BINARY>\n"); }

typedef enum Reg {
  _NO_REG = -1,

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

  // Segment registers
  ES,
  CS,
  SS,
  DS,

  _ACC = -2 // placeholder, to be determined using w bit
} Reg;

const char *register_names[] = {
    "al", "cl", "dl", "bl", "ah", "ch", "dh", "bh", "ax", "cx",
    "dx", "bx", "sp", "bp", "si", "di", "es", "cs", "ss", "ds",
};

const char *e_addr_bases[] = {"bx + si", "bx + di", "bp + si", "bp + di",
                              "si",      "di",      "bp",      "bx"};

Reg get_reg_value(u8 reg_raw, bit w) {
  { // assertions
    assert(reg_raw >= AL && "reg is too small");
    assert(reg_raw <= BH && "reg is too big");
    assert((w == 0 || w == 1) && "w is not 0 or 1");
  }
  return (Reg)(reg_raw + (w * 8));
}

Reg resolve_accumulator(bit w) { return (Reg)((u8)w * 8); }

const char *get_reg_str(Reg reg) {
  if (reg >= AL && reg <= DS) {
    return register_names[reg - AL];
  }

  switch (reg) {
  case _ACC:
    return "<UNRESOLVED ACC>";
  case _NO_REG:
    return "<UNSET REG>";
  default:
  }

  fprintf(stderr,
          "Invalid register can't be converted to string: %d.\nExiting.\n",
          reg);
  exit(1);
}

typedef enum Mnemonic {
  _NO_MNEMONIC = -1,

  // ADD/OR/ADC/SBB/AND/SUB/XOR/CMP are numbered by their "code" in imm ->
  // reg/mem instructions
  ADD = 0,
  OR = 1,
  ADC = 2,
  SBB = 3,
  AND = 4,
  SUB = 5,
  XOR = 6,
  CMP = 7,

  // Conditional jumps are numbered by their opcode
  JO = 0x70,
  JNO = 0x71,
  JB = 0x72,   // alt: JNAE
  JNB = 0x73,  // alt: JAE
  JZ = 0x74,   // alt: JE
  JNZ = 0x75,  // alt: JNE
  JBE = 0x76,  // alt: JA
  JNBE = 0x77, // alt: JNA
  JS = 0x78,
  JNS = 0x79,
  JP = 0x7A,     // alt: JPE
  JNP = 0x7B,    // alt: JPO
  JL = 0x7C,     // alt: JNGE
  JNL = 0x7D,    // alt: JGE
  JLE = 0x7E,    // alt: JNG
  JNLE = 0x7F,   // alt: JG
  LOOPNZ = 0xE0, // alt: LOOPNE
  LOOPZ = 0xE1,  // alt: LOOPE
  LOOP = 0xE2,
  JCXZ = 0xE3,

  // Flag transfers are numbered by their opcode
  PUSHF = 0x9C,
  POPF = 0x9D,
  SAHF = 0x9E,
  LAHF = 0x9F,

  // Interrupt instructions are numbered by their opcode
  INT3 = 0xCC,
  INT = 0XCD,
  INTO = 0XCE,
  IRET = 0XCF,

  MOV = 0x100, // start numbering above the opcode range
  INC,
  DEC,
  PUSH,
  POP,
  CALL,
  CALL_FAR,
  JMP,
  JMP_FAR,
  XCHG,
  IN,
  OUT,
  XLAT,
  LEA,
  LDS,
  LES,
  DAA,
  AAA,
  DAS,
  AAS,
  CBW,
  CWD,
  TEST,
  NOT,
  NEG,
  MUL,
  IMUL,
  DIV,
  IDIV,
  AAM,
  AAD,

  // Shift instructions
  ROL,
  ROR,
  RCL,
  RCR,
  SHL, // alt: SAL
  SHR,
  SAR,

  // String instructions
  MOVSB,
  MOVSW,
  CMPSB,
  CMPSW,
  STOSB,
  STOSW,
  LODSB,
  LODSW,
  SCASB,
  SCASW,

  REP,
  REPNZ,

  // Processor control instructions
  HLT,
  CMC,
  CLC,
  STC,
  CLI,
  STI,
  CLD,
  STD,
  WAIT,

  RET,
  RETF,

  LOCK,

  // Segment override prefix
  _SEGMENT = -6,

  // Placeholders that get resolved after reading second byte
  _IMMED,
  _SHIFT,
  _GRP1,
  _GRP2,
} Mnemonic;

const Mnemonic shift_mnemonics[] = {
    ROL, ROR, RCL, RCR, SHL, SHR, _NO_MNEMONIC, SAR,
};

const Mnemonic grp1_mnemonics[] = {
    TEST, _NO_MNEMONIC, NOT, NEG, MUL, IMUL, DIV, IDIV,
};

const Mnemonic grp2_mnemonics[] = {
    INC, DEC, CALL, CALL_FAR, JMP, JMP_FAR, PUSH, _NO_MNEMONIC,
};

const char *arithmetic_strs[] = {
    "add", "or", "adc", "sbb", "and", "sub", "xor", "cmp",
};

const char *conditional_transfer_strs[] = {
    "jo", "jno", "jb", "jnb", "jz",  "jnz",  "jbe",    "jnbe",  "js",   "jns",
    "jp", "jnp", "jl", "jnl", "jle", "jnle", "loopnz", "loopz", "loop", "jcxz",
};

const char *flag_transfer_strs[] = {"pushf", "popf", "sahf", "lahf"};

const char *interrupt_strs[] = {"int3", "int", "into", "iret"};

const char *uncategorised_mnemonic_strs[] = {
    "mov",     "inc",   "dec",   "push",  "pop",   "call",  "call far", "jmp",
    "jmp far", "xchg",  "in",    "out",   "xlat",  "lea",   "lds",      "les",
    "daa",     "aaa",   "das",   "aas",   "cbw",   "cwd",   "test",     "not",
    "neg",     "mul",   "imul",  "div",   "idiv",  "aam",   "aad",      "rol",
    "ror",     "rcl",   "rcr",   "shl",   "shr",   "sar",   "movsb",    "movsw",
    "cmpsb",   "cmpsw", "stosb", "stosw", "lodsb", "lodsw", "scasb",    "scasw",
    "rep",     "repnz", "hlt",   "cmc",   "clc",   "stc",   "cli",      "sti",
    "cld",     "std",   "wait",  "ret",   "retf",  "lock",
};

const char *get_mnemonic_str(Mnemonic mnemonic) {
  if (mnemonic >= ADD && mnemonic <= CMP) {
    return arithmetic_strs[mnemonic - ADD];
  }

  if (mnemonic >= JO && mnemonic <= JNLE) {
    return conditional_transfer_strs[mnemonic - JO];
  }

  if (mnemonic >= LOOPNZ && mnemonic <= JCXZ) {
    return conditional_transfer_strs[(mnemonic - LOOPNZ) + (JNLE - JO + 1)];
  }

  if (mnemonic >= PUSHF && mnemonic <= LAHF) {
    return flag_transfer_strs[mnemonic - PUSHF];
  }

  if (mnemonic >= INT3 && mnemonic <= IRET) {
    return interrupt_strs[mnemonic - INT3];
  }

  if (mnemonic >= MOV) {
    return uncategorised_mnemonic_strs[mnemonic - MOV];
  }

  switch (mnemonic) {
  case _SEGMENT:
    return "<SEGMENT OVERRIDE>";
  case _IMMED:
    return "<UNRESOLVED IMMEDIATE>";
  case _SHIFT:
    return "<UNRESOLVED SHIFT>";
  case _GRP1:
    return "<UNRESOLVED GRP1>";
  case _GRP2:
    return "<UNRESOLVED GRP2>";
  case _NO_MNEMONIC:
    return "<UNSET MNEMONIC>";
  default:
  }

  fprintf(stderr,
          "Invalid mnemonic can't be converted to string: %d.\nExiting.\n",
          mnemonic);
  exit(1);
}

// TODO: replace this with something sane whose size doesn't depend on the
// maximum offset value needed to be stored...
typedef struct JumpTable {
  // index 0 -> N: least significant -> most significant
  u64 bitfield[16];
} JumpTable;

JumpTable make_default_jump_table() {
  return (JumpTable){
      .bitfield = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  };
}

bool jump_table_contains_offset(JumpTable *jump_table, u32 offset) {
  u64 mask = 1lu << (offset % 64);
  return (bool)(jump_table->bitfield[offset / 64] & mask);
}

void add_jump_offset(JumpTable *jump_table, u32 offset) {
  u64 mask = 1lu << (offset % 64);
  size_t index = offset / 64;
  if ((jump_table->bitfield[index] & mask) == 0) {
    jump_table->bitfield[index] |= mask;
  }
}

// Starting bit positions for different fields.
//   0 = least significant bit of first byte,
//   7 = most significant bit of first byte,
//   8 = least significant bit of second byte,
//   etc.
//
// Negative values indicate fields don't exist
//
// MOD and R/M fields always have the same positions, if they exist, so they
// aren't tracked here.
struct FieldStartPositions {
  i8 w_pos;
  i8 d_pos;
  i8 s_pos;
  i8 v_pos;
  i8 z_pos;
  i8 reg_pos;
  i8 sr_pos;
} DefaultFieldStartPositions = {
    // TODO: maybe make these all -1 by default to avoid confusion, even if it
    // requires slightly more work
    .w_pos = 0,  .d_pos = 1,       .s_pos = -1,  .v_pos = -1,
    .z_pos = -1, .reg_pos = 3 + 8, .sr_pos = -1,
};
typedef struct FieldStartPositions FieldStartPositions;

struct FieldValues {
  bit w;
  bit d;
  bit s;
  bit v;
  bit z;
  u8 mod;
  u8 rm;
  Reg reg;
  u16 disp;
  u16 imm;
  const char *rm_str;
} DefaultFieldValues = {
    .w = 0,
    .d = 0,
    .s = 0,
    .v = 0,
    .z = 0,
    .mod = 0,
    .reg = _NO_REG,
    .rm = 0,
    .rm_str = NULL,
    .disp = 0,
    .imm = 0,
};
typedef struct FieldValues FieldValues;

typedef struct OperandStrings {
  char reg[16];
  char mem[32];
  char imm[32];
  char label[32];
} OperandStrings;

typedef enum ExplicitSizeMode {
  NONE,
  ON_IMMEDIATE,
  ON_MEM_ADDR,
} ExplicitSizeMode;

const char *explicit_sizes[] = {"byte", "word"};

typedef struct Instruction {
  Mnemonic mnemonic;
  FieldStartPositions field_positions;
  bool has_mod_rm;
  bool reg_mode;
  bool direct_addressing;
  u8 disp_bytes;
  u8 imm_bytes;
  bool needs_immediate;
  bool short_jump;
  u8 num_operands;
  bool reg_is_sr;
  ExplicitSizeMode explicit_size_mode;
  const char *explicit_size_str;
  u32 offset;
  Reg segment_prefix;
  FieldValues field_values;
  OperandStrings operands;
  // TODO: maybe figure out something more generic than dest/source
  const char *dest;
  const char *source;
} Instruction;

Instruction make_default_initialised_instruction() {
  return (Instruction){
      .mnemonic = _NO_MNEMONIC,
      .field_positions = DefaultFieldStartPositions,
      .field_values = DefaultFieldValues,
      .has_mod_rm = false,
      .reg_mode = false,
      .direct_addressing = false,
      .disp_bytes = 0,
      .imm_bytes = 0,
      .needs_immediate = false,
      .reg_is_sr = false,
      .explicit_size_mode = NONE,
      .explicit_size_str = NULL,
      .short_jump = false,
      .num_operands = 2, // common case
      .offset = 0,
      .segment_prefix = _NO_REG,
      .operands =
          (OperandStrings){
              .reg = {0},
              .mem = {0},
              .imm = {0},
              .label = {0},
          },
      .dest = NULL,
      .source = NULL,
  };
}

void fprint_instruction_debug(FILE *__restrict __stream,
                              Instruction *instruction) {
  fprintf(__stream,
          "{\n"
          "  offset:             %d\n"
          "  mnemonic:           '%s' (%d, %#x)\n"
          "  w:                  %#b, %hd\n"
          "  d:                  %#b, %hd\n"
          "  s:                  %#b, %hd\n"
          "  v:                  %#b, %hd\n"
          "  z:                  %#b, %hd\n"
          "  reg:                %s, %hd\n"
          "  mod:                0b%02b\n"
          "  rm:                 0b%03b\n"
          "  rm_str:            '%s', %p\n"
          "  disp:               %hu\n"
          "  imm:                %hu\n"
          "  reg_mode:           %d\n"
          "  has_mod_rm:         %d\n"
          "  direct_addressing:  %d\n"
          "  disp_bytes:         %hhu\n"
          "  imm_bytes:          %hhu\n"
          "  needs_immediate:    %d\n"
          "  reg_is_sr:          %d\n"
          "  explicit_size_mode: %d\n"
          "  explicit_size_str:  '%s'\n"
          "  short_jump:         %d\n"
          "  segment_prefix:     %s\n"
          "  num_operands:       %hhu\n"
          "  operands:\n"
          "    reg:              '%s', %p\n"
          "    mem:              '%s', %p\n"
          "    imm:              '%s', %p\n"
          "    label:            '%s', %p\n"
          "  dest:               '%s', %p\n"
          "  source:             '%s', %p\n"
          "}\n",
          instruction->offset, get_mnemonic_str(instruction->mnemonic),
          instruction->mnemonic, instruction->mnemonic,
          instruction->field_values.w, instruction->field_positions.w_pos,
          instruction->field_values.d, instruction->field_positions.d_pos,
          instruction->field_values.s, instruction->field_positions.s_pos,
          instruction->field_values.v, instruction->field_positions.v_pos,
          instruction->field_values.z, instruction->field_positions.z_pos,
          get_reg_str(instruction->field_values.reg),
          instruction->field_positions.reg_pos, instruction->field_values.mod,
          instruction->field_values.rm,
          (instruction->field_values.rm_str != NULL)
              ? instruction->field_values.rm_str
              : "<NULL>",
          (instruction->field_values.rm_str != NULL)
              ? instruction->field_values.rm_str
              : 0,
          instruction->field_values.disp, instruction->field_values.imm,
          instruction->reg_mode, instruction->has_mod_rm,
          instruction->direct_addressing, instruction->disp_bytes,
          instruction->imm_bytes, instruction->needs_immediate,
          instruction->reg_is_sr, instruction->explicit_size_mode,
          instruction->explicit_size_str, instruction->short_jump,
          get_reg_str(instruction->segment_prefix), instruction->num_operands,
          instruction->operands.reg, instruction->operands.reg,
          instruction->operands.mem, instruction->operands.mem,
          instruction->operands.imm, instruction->operands.imm,
          instruction->operands.label, instruction->operands.label,
          (instruction->dest != NULL) ? instruction->dest : "<NULL>",
          (instruction->dest != NULL) ? instruction->dest : 0,
          (instruction->source != NULL) ? instruction->source : "<NULL>",
          (instruction->source != NULL) ? instruction->source : 0);
}

void snprint_instruction_asm(char *__restrict __s, size_t __maxlen,
                             Instruction *instruction) {
  switch (instruction->num_operands) {
  case 0:
    snprintf(__s, __maxlen, "%s", get_mnemonic_str(instruction->mnemonic));
    return;
  case 1:
    snprintf(__s, __maxlen, "%s %s", get_mnemonic_str(instruction->mnemonic),
             instruction->dest);
    return;
  case 2:
    snprintf(__s, __maxlen, "%s %s, %s",
             get_mnemonic_str(instruction->mnemonic), instruction->dest,
             instruction->source);
    return;
  }
  fprintf(stderr,
          "Can't write ASM for instruction; invalid number of operands: "
          "%d.\nExiting.\n",
          instruction->num_operands);
  exit(1);
}

// TODO: stop with this nonsense. Lets read the entire file into memory.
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

u16 extract_bits(u16 all_bits, u8 num_bits, u8 start_pos) {
  assert(num_bits > 0);
  assert((start_pos + num_bits - 1) < 16);
  u16 mask = 1;
  while (--num_bits) {
    mask = (u16)(mask << 1) + 1;
  }
  return (all_bits & (mask << start_pos)) >> start_pos;
}

// Effective address options:
//  1. Direct address (e.g. [123])
//  2. Base or index only (e.g. [bp] or [si])
//  3. Base or index + displacement (e.g. [bp + 123])
//  4. Base + index (e.g. [bp + si])
//  5. Base + index + displacement (e.g. [bp + si + 123])
//
// Specifiers:
//  1. Explicit size (byte or word)
//  2. Segment prefix (es:, cs:, ss:, ds:)
void format_mem_addr_str(Instruction *instruction) {
  FieldValues *field_values = &instruction->field_values;
  OperandStrings *operands = &instruction->operands;
  size_t addr_str_index = 0;

  if (instruction->explicit_size_mode == ON_MEM_ADDR) {
    snprintf(&operands->mem[addr_str_index], 6, "%s ",
             instruction->explicit_size_str);
    addr_str_index += 5;
  }

  if (instruction->segment_prefix != _NO_REG) {
    snprintf(&operands->mem[addr_str_index], 4,
             "%s:", get_reg_str(instruction->segment_prefix));
    addr_str_index += 3;
  }

  size_t remaining_len = 32 - addr_str_index - 1;

  if (instruction->direct_addressing) {
    u16 addr_value = field_values->imm;
    if (instruction->disp_bytes > 0) {
      addr_value = field_values->disp;
    }
    snprintf(&operands->mem[addr_str_index], remaining_len, "[%hu]",
             addr_value);
  } else if (instruction->disp_bytes > 0 && field_values->disp > 0) {
    snprintf(&operands->mem[addr_str_index], remaining_len, "[%s + %hu]",
             field_values->rm_str, field_values->disp);
  } else {
    snprintf(&operands->mem[addr_str_index], remaining_len, "[%s]",
             field_values->rm_str);
  }
}

// Assumes REG field already decoded, if it exists
void decode_mod_rm(u8 second_byte, Instruction *instruction) {
  bit w = instruction->field_values.w;

  u8 mod = (second_byte & 0b11000000) >> 6;
  u8 rm = second_byte & 0b00000111;
  instruction->field_values.mod = mod;
  instruction->field_values.rm = rm;

  bool has_op_bits = false;
  bool immed_instruction = false;
  bool shift_instruction = false;
  bool grp1_instruction = false;

  if (instruction->mnemonic < _NO_MNEMONIC) {
    has_op_bits = true;
    u8 op_bits = (second_byte & 0b00111000) >> 3;
    switch (instruction->mnemonic) {
    case _IMMED:
      immed_instruction = true;
      instruction->mnemonic = (Mnemonic)op_bits;
      break;
    case _SHIFT:
      shift_instruction = true;
      instruction->mnemonic = shift_mnemonics[op_bits];
      break;
    case _GRP1:
      grp1_instruction = true;
      instruction->mnemonic = grp1_mnemonics[op_bits];
      if (instruction->mnemonic == TEST) {
        instruction->num_operands = 2;
        instruction->needs_immediate = true;
        instruction->imm_bytes = (u8)w + 1;
        instruction->source = instruction->operands.imm;
      }
      break;
    case _GRP2:
      instruction->mnemonic = grp2_mnemonics[op_bits];
      break;
    default:
    }
    instruction->dest = instruction->operands.mem;
  }

  if (mod == 0b11) {
    instruction->field_values.rm_str = get_reg_str(get_reg_value(rm, w));

    if (has_op_bits) {
      instruction->dest = instruction->field_values.rm_str;
      if (instruction->source == &instruction->operands.reg[0]) {
        instruction->reg_mode = true;
      }
      return;
    }

    instruction->reg_mode = true;
    if (instruction->field_values.d) {
      instruction->dest = instruction->operands.reg;
      instruction->source = instruction->field_values.rm_str;
    } else {
      instruction->dest = instruction->field_values.rm_str;
      instruction->source = instruction->operands.reg;
    }
    return;
  }

  if (immed_instruction || grp1_instruction || shift_instruction ||
      instruction->mnemonic == INC || instruction->mnemonic == DEC) {
    instruction->explicit_size_mode = ON_MEM_ADDR;
    instruction->explicit_size_str = explicit_sizes[w];
  }

  if (mod == 0b00 && rm == 0b110) {
    instruction->disp_bytes = 2;
    instruction->direct_addressing = true;
    return;
  }

  instruction->field_values.rm_str = e_addr_bases[rm];
  instruction->disp_bytes = mod;
  return;
}

void decode_operands(FILE *fp, u32 *byte_index, Instruction *instruction,
                     JumpTable *jump_table) {
  OperandStrings *operands = &(instruction->operands);

  if (instruction->short_jump) {
    // Next byte is an 8-bit *signed* instruction pointer increment
    u8 ip_inc =
        get_next_byte(fp, byte_index, "IP increment for conditional jump");

    // +2 is for the length of the current instruction in bytes
    u32 jump_offset = instruction->offset + 2 + (u32)(i8)ip_inc;
    add_jump_offset(jump_table, jump_offset);

    // TODO: don't repeat hardcoded label format here and in main()
    snprintf(operands->label, 31, "label_%u  ; inc: %hhd", jump_offset, ip_inc);
    instruction->dest = operands->label;
    return;
  }

  FieldValues *field_values = &(instruction->field_values);

  if (field_values->reg != _NO_REG) {
    snprintf(operands->reg, 16, "%s", get_reg_str(field_values->reg));
  }

  if (instruction->num_operands == 1 &&
      (instruction->dest == &operands->reg[0] ||
       instruction->dest == &field_values->rm_str[0])) {
    return;
  }

  // For 2-operand instructions, here are all the possibilities:
  // 1. reg <-> reg
  // 2. reg <-> mem (effective address, displacement)
  // 3. reg <-> mem (effective address, no displacement)
  // 4. reg <-> mem (direct address, displacement (mod=00, r/m=110))
  // 5. reg <-> mem (direct address, immediate)
  // 6. imm --> reg
  // 7. imm --> mem (effective address, displacement)
  // 8. imm --> mem (effective address, no displacement)
  // 9. imm --> mem (direct address, displacement (mod=00, r/m=110))

  // Case 1: reg <-> reg
  if (instruction->reg_mode) {
    // source/dest already set in decode_mod_rm
    return;
  }

  switch (instruction->disp_bytes) {
  case 1:
    u8 disp_lo = get_next_byte(fp, byte_index, "TODO");
    field_values->disp =
        (u16)((i8)disp_lo); // sign extend to 16 bits: use (i8) to get sign
    break;
  case 2:
    field_values->disp = get_next_word(fp, byte_index, "TODO");
    break;
  }

  switch (instruction->imm_bytes) {
  case 1:
    field_values->imm = (u16)get_next_byte(fp, byte_index, "TODO");
    break;
  case 2:
    field_values->imm = get_next_word(fp, byte_index, "TODO");
    break;
  }

  bool source_is_imm = instruction->source == &operands->imm[0];
  bool dest_is_imm = instruction->dest == &operands->imm[0];
  bool source_or_dest_is_imm = source_is_imm || dest_is_imm;

  // Case 6: imm -> reg
  if (source_is_imm && instruction->dest != &operands->mem[0]) {
    snprintf(operands->imm, 31, "%hu", field_values->imm);
    return;
  }

  // Now one of the operands is definitely a memory address
  format_mem_addr_str(instruction);

  if (instruction->explicit_size_mode == ON_IMMEDIATE) {
    snprintf(operands->imm, 31, "%s %hu", instruction->explicit_size_str,
             field_values->imm);
    return;
  } else if (instruction->explicit_size_mode == ON_MEM_ADDR && source_is_imm) {
    snprintf(operands->imm, 31, "%hu", field_values->imm);
    return;
  }

  // dest can be imm for OUT instructions
  if (source_or_dest_is_imm) {
    snprintf(operands->imm, 31, "%hu", field_values->imm);
  }

  if (instruction->num_operands == 1 &&
      instruction->dest == &operands->mem[0]) {
    return;
  }

  // Cases 2-5 are reg <-> mem
  if (!source_or_dest_is_imm) {
    // if D is 1 then REG is the destination, otherwise it is the source
    if (field_values->d) {
      instruction->dest = operands->reg;
      instruction->source = operands->mem;
    } else {
      instruction->dest = operands->mem;
      instruction->source = operands->reg;
    }
  }

  // TODO: should actually try and check that:
  // a) dest and source point to something (based on the number of operands)
  // b) the things they point to are not empty
}

// Helper function for common arithmetic imm -> accumulator instructions
void set_arithmetic_imm_to_acc_settings(Instruction *instruction) {
  instruction->field_values.reg = _ACC;
  instruction->needs_immediate = true;
  instruction->source = instruction->operands.imm;
  instruction->dest = instruction->operands.reg;
  instruction->field_positions.d_pos = -1;
  instruction->field_positions.reg_pos = -1;
}

void decode_opcode(FILE *fp, u32 *byte_index, u8 first_byte,
                   Instruction *instruction) {
  u8 hi = (first_byte & 0xF0) >> 4;
  u8 lo = first_byte & 0x0F;
  u8 lo_mod8 = lo % 8;

  FieldStartPositions *field_positions = &(instruction->field_positions);
  FieldValues *field_values = &(instruction->field_values);

  switch (hi) {
  case 0:
    if (lo < 6) {
      instruction->mnemonic = ADD;
      if (lo >= 4) {
        set_arithmetic_imm_to_acc_settings(instruction);
      } else {
        instruction->has_mod_rm = true;
      }
    } else if (lo >= 8 && lo <= 0xD) {
      instruction->mnemonic = OR;
      if (lo >= 0xC) {
        set_arithmetic_imm_to_acc_settings(instruction);
      } else {
        instruction->has_mod_rm = true;
      }
    } else {
      instruction->mnemonic = (lo == 7) ? POP : PUSH;
      instruction->num_operands = 1;
      instruction->dest = instruction->operands.reg;
      field_values->reg = (lo == 6) ? ES : CS;
      return;
    }
    break;
  case 1:
    if (lo < 6) {
      instruction->mnemonic = ADC;
      if (lo >= 4) {
        set_arithmetic_imm_to_acc_settings(instruction);
      } else {
        instruction->has_mod_rm = true;
      }
    } else if (lo < 0xE) {
      instruction->mnemonic = SBB;
      if (lo >= 0xC) {
        set_arithmetic_imm_to_acc_settings(instruction);
      } else {
        instruction->has_mod_rm = true;
      }
    } else {
      instruction->mnemonic = (lo % 8 == 6) ? PUSH : POP;
      instruction->num_operands = 1;
      instruction->dest = instruction->operands.reg;
      field_values->reg = (lo < 8) ? SS : DS;
      return;
    }
    break;
  case 2:
    if (lo < 6) {
      instruction->mnemonic = AND;
      if (lo >= 4) {
        set_arithmetic_imm_to_acc_settings(instruction);
      } else {
        instruction->has_mod_rm = true;
      }
    } else if (lo == 6) {
      instruction->mnemonic = _SEGMENT;
      instruction->segment_prefix = ES;
      instruction->num_operands = 0;
      return;
    } else if (lo == 7) {
      instruction->mnemonic = DAA;
      instruction->num_operands = 0;
      return;
    } else if (lo >= 8 && lo <= 0xD) {
      instruction->mnemonic = SUB;
      if (lo >= 0xC) {
        set_arithmetic_imm_to_acc_settings(instruction);
      } else {
        instruction->has_mod_rm = true;
      }
    } else if (lo == 0xE) {
      instruction->mnemonic = _SEGMENT;
      instruction->segment_prefix = CS;
      instruction->num_operands = 0;
      return;
    } else if (lo == 0xF) {
      instruction->mnemonic = DAS;
      instruction->num_operands = 0;
      return;
    }
    break;
  case 3:
    if (lo < 6) {
      instruction->mnemonic = XOR;
      if (lo >= 4) {
        set_arithmetic_imm_to_acc_settings(instruction);
      } else {
        instruction->has_mod_rm = true;
      }
    } else if (lo == 0x6) {
      instruction->mnemonic = _SEGMENT;
      instruction->segment_prefix = SS;
      instruction->num_operands = 0;
      return;
    } else if (lo == 7) {
      instruction->mnemonic = AAA;
      instruction->num_operands = 0;
      return;
    } else if (lo >= 8 && lo <= 0xD) {
      instruction->mnemonic = CMP;
      if (lo >= 0xC) {
        set_arithmetic_imm_to_acc_settings(instruction);
      } else {
        instruction->has_mod_rm = true;
      }
    } else if (lo == 0xE) {
      instruction->mnemonic = _SEGMENT;
      instruction->segment_prefix = DS;
      instruction->num_operands = 0;
      return;
    } else if (lo == 0xF) {
      instruction->mnemonic = AAS;
      instruction->num_operands = 0;
      return;
    }
    break;
  case 4:
    instruction->mnemonic = (lo < 8) ? INC : DEC;
    instruction->num_operands = 1;
    instruction->dest = instruction->operands.reg;
    field_values->reg = get_reg_value(lo % 8, 1);
    return;
  case 5:
    instruction->mnemonic = (lo < 8) ? PUSH : POP;
    instruction->num_operands = 1;
    instruction->dest = instruction->operands.reg;
    field_values->reg = get_reg_value(lo % 8, 1);
    return;
  case 7:
    // conditional jumps
    instruction->mnemonic = (Mnemonic)first_byte;
    instruction->short_jump = true;
    instruction->num_operands = 1;
    // These instructions have no fields so return directly
    return;
  case 8:
    if (lo < 4) {
      // immediate -> reg/mem
      instruction->mnemonic = _IMMED;
      instruction->needs_immediate = true;
      instruction->source = instruction->operands.imm;
      instruction->has_mod_rm = true;
      field_positions->d_pos = -1;
      field_positions->s_pos = 1; // not true for the logic ops (AND/OR/XOR)
      field_positions->reg_pos = -1;
    } else if (lo >= 4 && lo < 6) {
      instruction->mnemonic = TEST;
      instruction->has_mod_rm = true;
    } else if (lo >= 6 && lo < 8) {
      instruction->mnemonic = XCHG;
      instruction->has_mod_rm = true;
    } else if (lo >= 8 && lo < 0xC) {
      instruction->mnemonic = MOV;
      instruction->has_mod_rm = true;
    } else if (lo == 0xD) {
      instruction->mnemonic = LEA;
      instruction->has_mod_rm = true;
      field_positions->w_pos = -1;
      field_positions->d_pos = -1;
      field_values->w = 1; // no W bit, but lea only operates on 16-bit values
      field_values->d = 1; // no D bit, but lea only loads into registers
    } else if (lo == 0xF) {
      instruction->mnemonic = POP;
      instruction->num_operands = 1;
      instruction->has_mod_rm = true;
      instruction->dest = instruction->operands.mem;
      field_positions->w_pos = -1;
      field_positions->d_pos = -1;
      field_positions->reg_pos = -1;
    } else {
      instruction->mnemonic = MOV;
      instruction->has_mod_rm = true;
      instruction->reg_is_sr = true;
    }
    break;
  case 9:
    if (lo < 8) {
      // xchg accumulator, reg
      instruction->mnemonic = XCHG;
      field_values->reg = get_reg_value(lo % 8, 1);
      field_values->rm_str = get_reg_str(AX);
      instruction->reg_mode = true;
      instruction->dest = field_values->rm_str;
      instruction->source = instruction->operands.reg;
      return;
    } else if (lo == 8) {
      instruction->mnemonic = CBW;
      instruction->num_operands = 0;
      return;
    } else if (lo == 9) {
      instruction->mnemonic = CWD;
      instruction->num_operands = 0;
      return;
    } else if (lo == 0xB) {
      instruction->mnemonic = WAIT;
      instruction->num_operands = 0;
      return;
    } else if (lo >= 0xC) {
      // Flag transfer instructions
      instruction->mnemonic = (Mnemonic)first_byte;
      instruction->num_operands = 0;
      return;
    }
    break;
  case 0xA:
    if (lo < 4) {
      // mem <-> accumulator
      instruction->mnemonic = MOV;
      field_values->reg = _ACC;
      instruction->needs_immediate = true;
      instruction->direct_addressing = true;
      field_positions->d_pos = -1;
      field_positions->reg_pos = -1;
      field_values->d = (lo < 2) ? 1 : 0;
    } else if (lo < 8) {
      instruction->mnemonic = (Mnemonic)(MOVSB + lo - 4);
      instruction->num_operands = 0;
      return;
    } else if (lo >= 8 && lo < 0xA) {
      instruction->mnemonic = TEST;
      set_arithmetic_imm_to_acc_settings(instruction);
    } else {
      instruction->mnemonic = (Mnemonic)(STOSB + lo - 0xA);
      instruction->num_operands = 0;
      return;
    }
    break;
  case 0xB:
    // immediate -> reg
    instruction->mnemonic = MOV;
    instruction->needs_immediate = true;
    instruction->source = instruction->operands.imm;
    instruction->dest = instruction->operands.reg;
    field_positions->w_pos = 3;
    field_positions->d_pos = -1;
    field_positions->reg_pos = 0;
    break;
  case 0xC:
    if (lo_mod8 >= 2 && lo_mod8 < 4) {
      instruction->mnemonic = (lo > 8) ? RETF : RET;
      if (lo_mod8 % 2) {
        instruction->num_operands = 0;
        return;
      }
      instruction->num_operands = 1;
      instruction->needs_immediate = true;
      instruction->imm_bytes = 2;
      instruction->dest = instruction->operands.imm;
      field_positions->w_pos = -1;
      field_positions->d_pos = -1;
      field_positions->reg_pos = -1;
    } else if (lo == 4 || lo == 5) {
      instruction->mnemonic = (lo == 4) ? LES : LDS;
      instruction->has_mod_rm = true;
      field_positions->w_pos = -1;
      field_positions->d_pos = -1;
      field_values->w = 1; // no W bit, but lea only operates on 16-bit values
      field_values->d = 1; // no D bit, but lea only loads into registers
    } else if (lo == 6 || lo == 7) {
      // immediate -> mem
      instruction->mnemonic = MOV;
      instruction->needs_immediate = true;
      instruction->source = instruction->operands.imm;
      instruction->dest = instruction->operands.mem;
      instruction->has_mod_rm = true;
      instruction->explicit_size_mode = ON_IMMEDIATE;
      field_positions->d_pos = -1;
      field_positions->reg_pos = -1;
    } else if (lo >= 0xC) {
      instruction->mnemonic = (Mnemonic)first_byte;
      if (instruction->mnemonic == INT) {
        instruction->needs_immediate = true;
        instruction->imm_bytes = 1;
        instruction->dest = instruction->operands.imm;
        instruction->num_operands = 1;
        field_positions->d_pos = -1;
        field_positions->w_pos = -1;
        field_positions->reg_pos = -1;
      } else {
        instruction->num_operands = 0;
        return;
      }
    }
    break;
  case 0xD:
    if (lo < 4) {
      instruction->mnemonic = _SHIFT;
      instruction->has_mod_rm = true;
      field_positions->d_pos = -1;
      field_positions->v_pos = 1;
      field_positions->reg_pos = -1;
    } else if (lo < 6) {
      instruction->mnemonic = (lo == 4) ? AAM : AAD;
      instruction->num_operands = 0;
      // these instructions have no fields but have a two-byte encoding...
      get_next_byte(fp, byte_index, "second byte of AAM/AAD");
      return;
    } else if (lo == 7) {
      instruction->mnemonic = XLAT;
      instruction->num_operands = 0;
      return;
    }
    break;
  case 0xE:
    if (lo <= 3) {
      // conditional jumps
      instruction->mnemonic = (Mnemonic)first_byte;
      instruction->short_jump = true;
      instruction->num_operands = 1;
      // These instructions have no fields and just a single operand, so
      // return directly
      return;
    }
    if (lo_mod8 >= 4 && lo_mod8 < 8) {
      field_values->reg = _ACC;
      field_positions->d_pos = -1;
      field_positions->reg_pos = -1;
      if (lo >= 0xC) {
        field_values->rm_str = get_reg_str(DX);
        instruction->reg_mode = 1;
      } else {
        instruction->imm_bytes = 1;
      }
      if (lo_mod8 < 6) {
        instruction->mnemonic = IN;
        instruction->dest = instruction->operands.reg;
        instruction->source =
            (lo >= 0xC) ? field_values->rm_str : instruction->operands.imm;
      } else {
        instruction->mnemonic = OUT;
        instruction->source = instruction->operands.reg;
        instruction->dest =
            (lo >= 0xC) ? field_values->rm_str : instruction->operands.imm;
      }
    } else if (lo == 0xB) {
      instruction->mnemonic = JMP;
      instruction->short_jump = true;
      instruction->num_operands = 1;
      // These instructions have no fields so return directly
      return;
    }
    break;
  case 0xF:
    if (lo == 0) {
      instruction->mnemonic = LOCK;
      instruction->num_operands = 0;
      return;
    } else if (lo >= 2 && lo < 4) {
      instruction->mnemonic = (lo == 2) ? REPNZ : REP;
      instruction->num_operands = 0;
      return;
    } else if (lo >= 6 && lo < 8) {
      instruction->mnemonic = _GRP1;
      instruction->has_mod_rm = true;
      instruction->num_operands = 1;
      field_positions->d_pos = -1;
      field_positions->reg_pos = -1;
    } else if (lo >= 0xE) {
      instruction->mnemonic = _GRP2;
      instruction->has_mod_rm = true;
      instruction->num_operands = 1;
      field_positions->d_pos = -1;
      field_positions->reg_pos = -1;
      if (lo == 0xF) {
        field_positions->w_pos = -1;
        field_values->w = 1;
      }
    } else if (lo == 1) {
      // TODO: lock
    } else {
      // processor control instructions
      instruction->num_operands = 0;
      if (lo < 6) {
        instruction->mnemonic = (Mnemonic)(HLT + lo - 4);
      } else if (lo >= 8) {
        instruction->mnemonic = (Mnemonic)(CLC + lo - 8);
      }
      return;
    }
    break;
  }

  if (instruction->mnemonic == _NO_MNEMONIC) {
    fprintf(stderr,
            "Unrecognised first byte of instruction: 0b%08b "
            "(%#x,%hhu)\nExiting.\n",
            first_byte, first_byte, first_byte);
    exit(1);
  }

  // Part 2: optional second byte, get field values
  fprintf(stderr, "Instruction after decoding first byte: ");
  fprint_instruction_debug(stderr, instruction);

  u8 second_byte = 0;
  bool need_second_byte =
      (instruction->has_mod_rm) ||
      (field_positions->w_pos > 7 || field_positions->d_pos > 7 ||
       field_positions->s_pos > 7 || field_positions->v_pos > 7 ||
       field_positions->z_pos > 7 || field_positions->reg_pos > 7);

  if (need_second_byte) {
    // TODO: somehow specify errors better - maybe generate a description from
    // Instruction?
    second_byte =
        get_next_byte(fp, byte_index, "second byte of an instruction");
  }

  // second byte (or 0) then first byte
  u16 search_bits = (u16)(second_byte << 8) + first_byte;

  if (field_positions->s_pos >= 0) {
    field_values->s =
        (bit)extract_bits(search_bits, 1, (u8)field_positions->s_pos);
  }

  if (field_positions->w_pos >= 0) {
    field_values->w =
        (bit)extract_bits(search_bits, 1, (u8)field_positions->w_pos);

    if (instruction->needs_immediate) {
      if (field_values->w && (field_positions->s_pos >= 0 && field_values->s)) {
        // in this case, 8-bit imm gets sign-extended to fill a word-size slot
        // (reg or mem)
        instruction->imm_bytes = 1;
      } else {
        instruction->imm_bytes = (u8)field_values->w + 1;
      }
    }
  }

  if (field_positions->d_pos >= 0) {
    field_values->d =
        (bit)extract_bits(search_bits, 1, (u8)field_positions->d_pos);
  }

  if (field_positions->v_pos >= 0) {
    // For _SHIFT instructions
    field_values->v =
        (bit)extract_bits(search_bits, 1, (u8)field_positions->v_pos);
    if (field_values->v) {
      field_values->reg = CL;
      instruction->source = instruction->operands.reg;
    } else {
      instruction->source = instruction->operands.imm;
      field_values->imm = 1;
    }
  }

  if (field_positions->z_pos >= 0) {
    field_values->z =
        (bit)extract_bits(search_bits, 1, (u8)field_positions->z_pos);
  }

  if (field_positions->reg_pos >= 0) {
    if (instruction->reg_is_sr) {
      field_values->reg =
          ES + (u8)extract_bits(search_bits, 2, (u8)field_positions->reg_pos);
    } else {
      field_values->reg = get_reg_value(
          (u8)extract_bits(search_bits, 3, (u8)field_positions->reg_pos),
          field_values->w);
    }
  }

  // There are several cases where we need an explicit "byte" or "word"
  // specifier:
  //  1. MOV mem, (explicit size) imm
  //    - size is determined by w
  //  2. ARITHMETIC OP, (explicit size) mem, imm
  //    - size is determined by s and w
  // The rationale is always to specify how much memory should be written
  // at the destination

  // Case 1:
  if (instruction->explicit_size_mode != NONE && instruction->mnemonic == MOV) {
    instruction->explicit_size_str = explicit_sizes[field_values->w];
  }

  // Case 2:
  //
  // The assembler needs to know how to set w and s bits.
  //
  // If it sees an immediate that doesn't fit into a byte, set s,w = 0,1.
  //
  // Otherwise:
  //  - explicit "byte" -> s,w = 0,0
  //  - explicit "word" -> sign-extend the 8-bit to 16-bit: s,w = 1,1
  if (instruction->mnemonic == _IMMED && (field_values->w == field_values->s)) {
    instruction->explicit_size_mode = ON_MEM_ADDR;
    instruction->explicit_size_str = explicit_sizes[field_values->s];
  }

  // For accumulator instructions, resolve the accumulator register with w bit
  // These instructions don't have a REG field, so need to handle it
  // separately
  if (field_values->reg == _ACC) {
    Reg acc = resolve_accumulator(field_values->w);
    field_values->reg = acc;
  }

  // mod and r/m are always together
  if (instruction->has_mod_rm) {
    decode_mod_rm(second_byte, instruction);
  }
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
  u8 first_byte;
  u32 byte_index = 0;
  u32 offset = 0;
  u32 instruction_count = 0;
  i32 exit_status = 0;

  Instruction curr_instruction;
  JumpTable jump_table = make_default_jump_table();

  char asm_instructions[512][128];
  u32 instruction_offsets[512];
  bool is_prefix_instruction[512];

  Reg segment_prefix = _NO_REG;

  while ((curr_byte_or_eof = get_next_byte_or_eof(fp, &byte_index)) != EOF) {
    first_byte = (u8)curr_byte_or_eof;

    curr_instruction = make_default_initialised_instruction();
    offset = byte_index - 1;
    curr_instruction.offset = offset;
    curr_instruction.segment_prefix = segment_prefix;
    instruction_offsets[instruction_count] = offset;

    // LOOP INVARIANT:
    //  - Top of loop always starts at a new instruction.

    decode_opcode(fp, &byte_index, first_byte, &curr_instruction);
    fprintf(stderr, "Instruction after decode_op: ");
    fprint_instruction_debug(stderr, &curr_instruction);

    if (curr_instruction.num_operands > 0) {
      decode_operands(fp, &byte_index, &curr_instruction, &jump_table);
      fprintf(stderr, "Instruction after decode_operands: ");
      fprint_instruction_debug(stderr, &curr_instruction);
    }

    if (curr_instruction.mnemonic == _SEGMENT) {
      segment_prefix = curr_instruction.segment_prefix;
      continue;
    }

    is_prefix_instruction[instruction_count] =
        curr_instruction.mnemonic == REP ||
        curr_instruction.mnemonic == REPNZ || curr_instruction.mnemonic == LOCK;

    if (!is_prefix_instruction[instruction_count]) {
      segment_prefix = _NO_REG;
    }

    snprint_instruction_asm(asm_instructions[instruction_count], 127,
                            &curr_instruction);
    fprintf(stderr, "Instruction ASM:\n%s\n",
            asm_instructions[instruction_count]);

    instruction_count++;
    fprintf(stderr, "Instruction count: %d\n", instruction_count);
  }

  fprintf(stderr, "=========================================\n");

  for (u32 i = 0; i < instruction_count; i++) {
    offset = instruction_offsets[i];
    if (jump_table_contains_offset(&jump_table, offset)) {
      fprintf(stdout, "label_%u:\n", offset);
    }
    if (!is_prefix_instruction[i]) {
      fprintf(stdout, "%s\n", asm_instructions[i]);
    } else {
      fprintf(stdout, "%s ", asm_instructions[i]);
    }
  }

  if (fp) {
    fclose(fp);
  }
  return exit_status;
}
