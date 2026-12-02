#include <stdio.h>

#include "runtime/runtime.h"

namespace {

inline uint32_t Reg(const CpuContext *ctx, uint32_t r) {
  return static_cast<uint32_t>(ctx->gpr[r].lo);
}

inline int32_t Signed32(uint32_t value) {
  return static_cast<int32_t>(value);
}

inline uint32_t SignExtend16(uint32_t value) {
  return static_cast<uint32_t>(
      static_cast<int32_t>(static_cast<int16_t>(value)));
}

void ExecuteOne(CpuContext *ctx) {
  const uint32_t pc = ctx->pc;
  const uint32_t raw = rc_read32(ctx, pc);
  const uint32_t op = raw >> 26;
  const uint32_t rs = (raw >> 21) & 0x1Fu;
  const uint32_t rt = (raw >> 16) & 0x1Fu;
  const uint32_t rd = (raw >> 11) & 0x1Fu;
  const uint32_t sa = (raw >> 6) & 0x1Fu;
  const uint32_t funct = raw & 0x3Fu;
  const uint32_t imm = raw & 0xFFFFu;
  const uint32_t target = (pc & 0xF0000000u) | ((raw & 0x03FFFFFFu) << 2);

  ctx->instruction_count++;

  switch (op) {
    case 0x00:  // SPECIAL
      switch (funct) {
        case 0x00:  // SLL
          rc_gpr_set32(ctx, rd, Reg(ctx, rt) << (sa & 31u));
          ctx->pc = pc + 4u;
          return;
        case 0x02:  // SRL
          rc_gpr_set32(ctx, rd, Reg(ctx, rt) >> (sa & 31u));
          ctx->pc = pc + 4u;
          return;
        case 0x03:  // SRA
          rc_gpr_set32(
              ctx, rd,
              static_cast<uint32_t>(Signed32(Reg(ctx, rt)) >> (sa & 31u)));
          ctx->pc = pc + 4u;
          return;
        case 0x04:  // SLLV
          rc_gpr_set32(ctx, rd, Reg(ctx, rt) << (Reg(ctx, rs) & 31u));
          ctx->pc = pc + 4u;
          return;
        case 0x06:  // SRLV
          rc_gpr_set32(ctx, rd, Reg(ctx, rt) >> (Reg(ctx, rs) & 31u));
          ctx->pc = pc + 4u;
          return;
        case 0x07:  // SRAV
          rc_gpr_set32(ctx, rd,
                       static_cast<uint32_t>(Signed32(Reg(ctx, rt)) >>
                                             (Reg(ctx, rs) & 31u)));
          ctx->pc = pc + 4u;
          return;
        case 0x08: {  // JR
          const uint32_t dest = Reg(ctx, rs);
          ctx->pc = pc + 4u;
          ExecuteOne(ctx);
          ctx->pc = dest;
          return;
        }
        case 0x09: {  // JALR
          const uint32_t dest = Reg(ctx, rs);
          rc_gpr_set32(ctx, rd, pc + 8u);
          ctx->pc = pc + 4u;
          ExecuteOne(ctx);
          ctx->pc = dest;
          return;
        }
        case 0x0C:  // SYSCALL
          rc_syscall(ctx, (raw >> 6) & 0xFFFFFu);
          ctx->pc = pc + 4u;
          return;
        case 0x0D:  // BREAK
          rc_log_line("interpreter: BREAK");
          ctx->exit_code = 0xBAD40000u | (pc & 0xFFFFu);
          ctx->halted = 1;
          return;
        case 0x21:  // ADDU
          rc_gpr_set32(ctx, rd, Reg(ctx, rs) + Reg(ctx, rt));
          ctx->pc = pc + 4u;
          return;
        case 0x23:  // SUBU
          rc_gpr_set32(ctx, rd, Reg(ctx, rs) - Reg(ctx, rt));
          ctx->pc = pc + 4u;
          return;
        case 0x24:  // AND
          rc_gpr_set32(ctx, rd, Reg(ctx, rs) & Reg(ctx, rt));
          ctx->pc = pc + 4u;
          return;
        case 0x25:  // OR
          rc_gpr_set32(ctx, rd, Reg(ctx, rs) | Reg(ctx, rt));
          ctx->pc = pc + 4u;
          return;
        case 0x26:  // XOR
          rc_gpr_set32(ctx, rd, Reg(ctx, rs) ^ Reg(ctx, rt));
          ctx->pc = pc + 4u;
          return;
        case 0x27:  // NOR
          rc_gpr_set32(ctx, rd, ~(Reg(ctx, rs) | Reg(ctx, rt)));
          ctx->pc = pc + 4u;
          return;
        case 0x2A:  // SLT
          rc_gpr_set32(
              ctx, rd,
              Signed32(Reg(ctx, rs)) < Signed32(Reg(ctx, rt)) ? 1u : 0u);
          ctx->pc = pc + 4u;
          return;
        case 0x2B:  // SLTU
          rc_gpr_set32(ctx, rd, Reg(ctx, rs) < Reg(ctx, rt) ? 1u : 0u);
          ctx->pc = pc + 4u;
          return;
        case 0x2D:  // DADDU
          rc_gpr_set64(ctx, rd, ctx->gpr[rs].lo + ctx->gpr[rt].lo);
          ctx->pc = pc + 4u;
          return;
        case 0x2F:  // DSUBU
          rc_gpr_set64(ctx, rd, ctx->gpr[rs].lo - ctx->gpr[rt].lo);
          ctx->pc = pc + 4u;
          return;
        default:
          break;
      }
      break;
    case 0x01: {                                                       // REGIMM
      const bool take = (rt == 0x00)   ? (Signed32(Reg(ctx, rs)) < 0)  // BLTZ
                        : (rt == 0x01) ? (Signed32(Reg(ctx, rs)) >= 0)  // BGEZ
                                       : false;
      const uint32_t dest = pc + 4u + (SignExtend16(imm) << 2);
      ctx->pc = pc + 4u;
      ExecuteOne(ctx);
      ctx->pc = take ? dest : pc + 8u;
      return;
    }
    case 0x02: {  // J
      ctx->pc = pc + 4u;
      ExecuteOne(ctx);
      ctx->pc = target;
      return;
    }
    case 0x03: {  // JAL
      rc_gpr_set32(ctx, 31, pc + 8u);
      ctx->pc = pc + 4u;
      ExecuteOne(ctx);
      ctx->pc = target;
      return;
    }
    case 0x04:    // BEQ
    case 0x14: {  // BEQL (treated as BEQ in the fallback)
      const bool take = Reg(ctx, rs) == Reg(ctx, rt);
      const uint32_t dest = pc + 4u + (SignExtend16(imm) << 2);
      ctx->pc = pc + 4u;
      ExecuteOne(ctx);
      ctx->pc = take ? dest : pc + 8u;
      return;
    }
    case 0x05:    // BNE
    case 0x15: {  // BNEL
      const bool take = Reg(ctx, rs) != Reg(ctx, rt);
      const uint32_t dest = pc + 4u + (SignExtend16(imm) << 2);
      ctx->pc = pc + 4u;
      ExecuteOne(ctx);
      ctx->pc = take ? dest : pc + 8u;
      return;
    }
    case 0x06: {  // BLEZ
      const bool take = Signed32(Reg(ctx, rs)) <= 0;
      const uint32_t dest = pc + 4u + (SignExtend16(imm) << 2);
      ctx->pc = pc + 4u;
      ExecuteOne(ctx);
      ctx->pc = take ? dest : pc + 8u;
      return;
    }
    case 0x07: {  // BGTZ
      const bool take = Signed32(Reg(ctx, rs)) > 0;
      const uint32_t dest = pc + 4u + (SignExtend16(imm) << 2);
      ctx->pc = pc + 4u;
      ExecuteOne(ctx);
      ctx->pc = take ? dest : pc + 8u;
      return;
    }
    case 0x08:  // ADDI (wrapping; traps are not modelled)
    case 0x09:  // ADDIU
      rc_gpr_set32(ctx, rt, Reg(ctx, rs) + SignExtend16(imm));
      ctx->pc = pc + 4u;
      return;
    case 0x0A:  // SLTI
      rc_gpr_set32(
          ctx, rt,
          Signed32(Reg(ctx, rs)) < Signed32(SignExtend16(imm)) ? 1u : 0u);
      ctx->pc = pc + 4u;
      return;
    case 0x0B:  // SLTIU
      rc_gpr_set32(ctx, rt, Reg(ctx, rs) < SignExtend16(imm) ? 1u : 0u);
      ctx->pc = pc + 4u;
      return;
    case 0x0C:  // ANDI
      rc_gpr_set32(ctx, rt, Reg(ctx, rs) & imm);
      ctx->pc = pc + 4u;
      return;
    case 0x0D:  // ORI
      rc_gpr_set32(ctx, rt, Reg(ctx, rs) | imm);
      ctx->pc = pc + 4u;
      return;
    case 0x0E:  // XORI
      rc_gpr_set32(ctx, rt, Reg(ctx, rs) ^ imm);
      ctx->pc = pc + 4u;
      return;
    case 0x0F:  // LUI
      rc_gpr_set32(ctx, rt, imm << 16);
      ctx->pc = pc + 4u;
      return;
    case 0x18:  // DADDI
    case 0x19:  // DADDIU
      rc_gpr_set64(ctx, rt,
                   ctx->gpr[rs].lo + static_cast<uint64_t>(static_cast<int64_t>(
                                         Signed32(SignExtend16(imm)))));
      ctx->pc = pc + 4u;
      return;
    case 0x20:  // LB
      rc_gpr_set32(
          ctx, rt,
          static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(
              rc_read8(ctx, Reg(ctx, rs) + SignExtend16(imm))))));
      ctx->pc = pc + 4u;
      return;
    case 0x21:  // LH
      rc_gpr_set32(
          ctx, rt,
          static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(
              rc_read16(ctx, Reg(ctx, rs) + SignExtend16(imm))))));
      ctx->pc = pc + 4u;
      return;
    case 0x23:  // LW
      rc_gpr_set32(ctx, rt, rc_read32(ctx, Reg(ctx, rs) + SignExtend16(imm)));
      ctx->pc = pc + 4u;
      return;
    case 0x24:  // LBU
      rc_gpr_set32(ctx, rt, rc_read8(ctx, Reg(ctx, rs) + SignExtend16(imm)));
      ctx->pc = pc + 4u;
      return;
    case 0x25:  // LHU
      rc_gpr_set32(ctx, rt, rc_read16(ctx, Reg(ctx, rs) + SignExtend16(imm)));
      ctx->pc = pc + 4u;
      return;
    case 0x27:  // LWU
      rc_gpr_set64(ctx, rt, rc_read32(ctx, Reg(ctx, rs) + SignExtend16(imm)));
      ctx->pc = pc + 4u;
      return;
    case 0x28:  // SB
      rc_write8(ctx, Reg(ctx, rs) + SignExtend16(imm),
                static_cast<uint8_t>(Reg(ctx, rt)));
      ctx->pc = pc + 4u;
      return;
    case 0x29:  // SH
      rc_write16(ctx, Reg(ctx, rs) + SignExtend16(imm),
                 static_cast<uint16_t>(Reg(ctx, rt)));
      ctx->pc = pc + 4u;
      return;
    case 0x2B:  // SW
      rc_write32(ctx, Reg(ctx, rs) + SignExtend16(imm), Reg(ctx, rt));
      ctx->pc = pc + 4u;
      return;
    case 0x37:  // LD
      rc_gpr_set64(ctx, rt, rc_read64(ctx, Reg(ctx, rs) + SignExtend16(imm)));
      ctx->pc = pc + 4u;
      return;
    case 0x3F:  // SD
      rc_write64(ctx, Reg(ctx, rs) + SignExtend16(imm), ctx->gpr[rt].lo);
      ctx->pc = pc + 4u;
      return;
    default:
      break;
  }

  char line[96];
  snprintf(line, sizeof(line),
           "interpreter: unsupported opcode 0x%02X at 0x%08X", op, pc);
  rc_log_line(line);
  ctx->exit_code = 0xBAD60000u | (pc & 0xFFFFu);
  ctx->halted = 1;
}

}  // namespace

void rc_interpret(CpuContext *ctx, uint32_t addr, uint32_t max_instructions) {
  if (ctx == nullptr)
    return;
  ctx->pc = addr;
  uint32_t executed = 0;
  while (!ctx->halted && executed < max_instructions) {
    ExecuteOne(ctx);
    ++executed;
  }
}