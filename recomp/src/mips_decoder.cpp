#include "recomp/mips_decoder.h"

namespace recomp {
namespace {

void Set(Instruction *ins, Op op) {
  ins->op = op;
  ins->valid = op != Op::kUnknown;
}

void SetDelay(Instruction *ins, Op op) {
  Set(ins, op);
  ins->has_delay_slot = ins->valid;
}

void DecodeSpecial(Instruction *ins) {
  const uint32_t f = ins->funct;
  switch (f) {
    case 0x00:
      Set(ins, ins->raw == 0 ? Op::kNop : Op::kSll);
      return;
    case 0x01:
      Set(ins, Op::kMovci);
      return;  // MOVCI, decoded but unsupported
    case 0x02:
      Set(ins, Op::kSrl);
      return;
    case 0x03:
      Set(ins, Op::kSra);
      return;
    case 0x04:
      Set(ins, Op::kSllv);
      return;
    case 0x06:
      Set(ins, Op::kSrlv);
      return;
    case 0x07:
      Set(ins, Op::kSrav);
      return;
    case 0x08:
      SetDelay(ins, Op::kJr);
      return;
    case 0x09:
      SetDelay(ins, Op::kJalr);
      return;
    case 0x0A:
      Set(ins, Op::kMovz);
      return;
    case 0x0B:
      Set(ins, Op::kMovn);
      return;
    case 0x0C:
      Set(ins, Op::kSyscall);
      return;
    case 0x0D:
      Set(ins, Op::kBreak);
      return;
    case 0x0F:
      Set(ins, Op::kSync);
      return;
    case 0x10:
      Set(ins, Op::kMfhi);
      return;
    case 0x11:
      Set(ins, Op::kMthi);
      return;
    case 0x12:
      Set(ins, Op::kMflo);
      return;
    case 0x13:
      Set(ins, Op::kMtlo);
      return;
    case 0x14:
      Set(ins, Op::kDsllv);
      return;
    case 0x16:
      Set(ins, Op::kDsrlv);
      return;
    case 0x17:
      Set(ins, Op::kDsrav);
      return;
    case 0x18:
      Set(ins, Op::kMult);
      return;
    case 0x19:
      Set(ins, Op::kMultu);
      return;
    case 0x1A:
      Set(ins, Op::kDiv);
      return;
    case 0x1B:
      Set(ins, Op::kDivu);
      return;
    case 0x1C:
      Set(ins, Op::kDmult);
      return;
    case 0x1D:
      Set(ins, Op::kDmultu);
      return;
    case 0x1E:
      Set(ins, Op::kDdiv);
      return;
    case 0x1F:
      Set(ins, Op::kDdivu);
      return;
    case 0x20:
    case 0x21:
      Set(ins, f == 0x20 ? Op::kAdd : Op::kAddu);
      return;
    case 0x22:
    case 0x23:
      Set(ins, f == 0x22 ? Op::kSub : Op::kSubu);
      return;
    case 0x24:
      Set(ins, Op::kAnd);
      return;
    case 0x25:
      Set(ins, Op::kOr);
      return;
    case 0x26:
      Set(ins, Op::kXor);
      return;
    case 0x27:
      Set(ins, Op::kNor);
      return;
    case 0x2A:
      Set(ins, Op::kSlt);
      return;
    case 0x2B:
      Set(ins, Op::kSltu);
      return;
    case 0x2C:
    case 0x2D:
      Set(ins, f == 0x2C ? Op::kDadd : Op::kDaddu);
      return;
    case 0x2E:
    case 0x2F:
      Set(ins, f == 0x2E ? Op::kDsub : Op::kDsubu);
      return;
    case 0x30:
      Set(ins, Op::kTge);
      return;
    case 0x31:
      Set(ins, Op::kTgeu);
      return;
    case 0x32:
      Set(ins, Op::kTlt);
      return;
    case 0x33:
      Set(ins, Op::kTltu);
      return;
    case 0x34:
      Set(ins, Op::kTeq);
      return;
    case 0x36:
      Set(ins, Op::kTne);
      return;
    case 0x38:
      Set(ins, Op::kDsll);
      return;
    case 0x3A:
      Set(ins, Op::kDsrl);
      return;
    case 0x3B:
      Set(ins, Op::kDsra);
      return;
    case 0x3C:
      Set(ins, Op::kDsll32);
      return;
    case 0x3E:
      Set(ins, Op::kDsrl32);
      return;
    case 0x3F:
      Set(ins, Op::kDsra32);
      return;
    default:
      Set(ins, Op::kUnknown);
      return;
  }
}

void DecodeRegImm(Instruction *ins) {
  switch (ins->rt) {
    case 0x00:
      SetDelay(ins, Op::kBltz);
      return;
    case 0x01:
      SetDelay(ins, Op::kBgez);
      return;
    case 0x02:
      SetDelay(ins, Op::kBltzl);
      return;
    case 0x03:
      SetDelay(ins, Op::kBgezl);
      return;
    case 0x10:
      SetDelay(ins, Op::kBltzal);
      return;
    case 0x11:
      SetDelay(ins, Op::kBgezal);
      return;
    case 0x12:
      SetDelay(ins, Op::kBltzall);
      return;
    case 0x13:
      SetDelay(ins, Op::kBgezall);
      return;
    default:
      Set(ins, Op::kUnknown);
      return;
  }
}

void DecodeCop0(Instruction *ins) {
  if (ins->rs == 0x00) {
    Set(ins, Op::kMfc0);
    return;
  }
  if (ins->rs == 0x04) {
    Set(ins, Op::kMtc0);
    return;
  }
  if (ins->rs == 0x10) {
    switch (ins->funct) {
      case 0x01:
        Set(ins, Op::kTlbr);
        return;
      case 0x02:
        Set(ins, Op::kTlbwi);
        return;
      case 0x06:
        Set(ins, Op::kTlbwr);
        return;
      case 0x08:
        Set(ins, Op::kTlbp);
        return;
      case 0x18:
        Set(ins, Op::kEret);
        return;
      case 0x38:
        Set(ins, Op::kDi);
        return;
      case 0x39:
        Set(ins, Op::kEi);
        return;
      default:
        Set(ins, Op::kUnknown);
        return;
    }
  }
  Set(ins, Op::kUnknown);
}

void DecodeCop1(Instruction *ins) {
  const uint32_t rs = ins->rs;
  const uint32_t funct = ins->funct;
  if (rs == 0x00) {
    Set(ins, Op::kMfc1);
    return;
  }
  if (rs == 0x01) {
    Set(ins, Op::kDmfc1);
    return;
  }
  if (rs == 0x02) {
    Set(ins, Op::kCfc1);
    return;
  }
  if (rs == 0x04) {
    Set(ins, Op::kMtc1);
    return;
  }
  if (rs == 0x05) {
    Set(ins, Op::kDmtc1);
    return;
  }
  if (rs == 0x06) {
    Set(ins, Op::kCtc1);
    return;
  }
  if (rs == 0x08) {
    switch (ins->rt) {
      case 0x00:
        SetDelay(ins, Op::kBc1f);
        return;
      case 0x01:
        SetDelay(ins, Op::kBc1t);
        return;
      case 0x02:
        SetDelay(ins, Op::kBc1fl);
        return;
      case 0x03:
        SetDelay(ins, Op::kBc1tl);
        return;
      default:
        Set(ins, Op::kUnknown);
        return;
    }
  }
  if (rs == 0x10 || rs == 0x11 || rs == 0x14) {
    ins->fmt = rs == 0x10 ? 0 : (rs == 0x11 ? 1 : 2);
    switch (funct) {
      case 0x00:
        Set(ins, Op::kFAdd);
        return;
      case 0x01:
        Set(ins, Op::kFSub);
        return;
      case 0x02:
        Set(ins, Op::kFMul);
        return;
      case 0x03:
        Set(ins, Op::kFDiv);
        return;
      case 0x04:
        Set(ins, Op::kFSqrt);
        return;
      case 0x05:
        Set(ins, Op::kFAbs);
        return;
      case 0x06:
        Set(ins, Op::kFMov);
        return;
      case 0x07:
        Set(ins, Op::kFNeg);
        return;
      case 0x0C:
        Set(ins, Op::kFRoundW);
        return;
      case 0x0D:
        Set(ins, Op::kFTruncW);
        return;
      case 0x0E:
        Set(ins, Op::kFCeilW);
        return;
      case 0x0F:
        Set(ins, Op::kFFloorW);
        return;
      case 0x20:
        Set(ins, Op::kFCvtS);
        return;
      case 0x21:
        Set(ins, Op::kFCvtD);
        return;
      case 0x24:
        Set(ins, Op::kFCvtW);
        return;
      case 0x30:
        Set(ins, Op::kFCfalse);
        return;  // C.F
      case 0x31:
        Set(ins, Op::kFCun);
        return;  // C.UN
      case 0x32:
        Set(ins, Op::kFCeq);
        return;  // C.EQ
      case 0x34:
        Set(ins, Op::kFClt);
        return;  // C.OLT
      case 0x36:
        Set(ins, Op::kFCle);
        return;  // C.OLE
      case 0x3C:
        Set(ins, Op::kFClt);
        return;  // C.LT
      case 0x3E:
        Set(ins, Op::kFCle);
        return;  // C.LE
      default:
        Set(ins, Op::kUnknown);
        return;
    }
  }
  Set(ins, Op::kUnknown);
}

void DecodeCop2(Instruction *ins) {
  if (ins->rs == 0x01) {
    Set(ins, Op::kQmfc2);
    return;
  }
  if (ins->rs == 0x02) {
    Set(ins, Op::kCfc2);
    return;
  }
  if (ins->rs == 0x05) {
    Set(ins, Op::kQmtc2);
    return;
  }
  if (ins->rs == 0x06) {
    Set(ins, Op::kCtc2);
    return;
  }
  Set(ins, Op::kUnknown);
}

void DecodeMmi(Instruction *ins) {
  switch (ins->funct) {
    case 0x00:
      Set(ins, Op::kMadd);
      return;
    case 0x01:
      Set(ins, Op::kMaddu);
      return;
    case 0x10:
      Set(ins, Op::kMfhi1);
      return;
    case 0x11:
      Set(ins, Op::kMthi1);
      return;
    case 0x12:
      Set(ins, Op::kMflo1);
      return;
    case 0x13:
      Set(ins, Op::kMtlo1);
      return;
    case 0x18:
      Set(ins, Op::kMult1);
      return;
    case 0x19:
      Set(ins, Op::kMultu1);
      return;
    case 0x1A:
      Set(ins, Op::kDiv1);
      return;
    case 0x1B:
      Set(ins, Op::kDivu1);
      return;
    case 0x20:
      Set(ins, Op::kMadd1);
      return;
    case 0x21:
      Set(ins, Op::kMaddu1);
      return;
    default:
      Set(ins, Op::kUnknown);
      return;
  }
}

}  // namespace

bool Decode(uint32_t pc, uint32_t raw, Instruction *out) {
  if (out == nullptr)
    return false;
  Instruction ins;
  ins.pc = pc;
  ins.raw = raw;
  ins.opcode = raw >> 26;
  ins.rs = (raw >> 21) & 0x1Fu;
  ins.rt = (raw >> 16) & 0x1Fu;
  ins.rd = (raw >> 11) & 0x1Fu;
  ins.sa = (raw >> 6) & 0x1Fu;
  ins.funct = raw & 0x3Fu;
  ins.imm = raw & 0xFFFFu;
  ins.simm = static_cast<int32_t>(static_cast<int16_t>(ins.imm));
  ins.target = (pc & 0xF0000000u) | ((raw & 0x03FFFFFFu) << 2);

  switch (ins.opcode) {
    case 0x00:
      DecodeSpecial(&ins);
      break;
    case 0x01:
      DecodeRegImm(&ins);
      break;
    case 0x02:
      SetDelay(&ins, Op::kJ);
      break;
    case 0x03:
      SetDelay(&ins, Op::kJal);
      break;
    case 0x04:
      SetDelay(&ins, Op::kBeq);
      break;
    case 0x05:
      SetDelay(&ins, Op::kBne);
      break;
    case 0x06:
      SetDelay(&ins, Op::kBlez);
      break;
    case 0x07:
      SetDelay(&ins, Op::kBgtz);
      break;
    case 0x08:
      Set(&ins, Op::kAddi);
      break;
    case 0x09:
      Set(&ins, Op::kAddiu);
      break;
    case 0x0A:
      Set(&ins, Op::kSlti);
      break;
    case 0x0B:
      Set(&ins, Op::kSltiu);
      break;
    case 0x0C:
      Set(&ins, Op::kAndi);
      break;
    case 0x0D:
      Set(&ins, Op::kOri);
      break;
    case 0x0E:
      Set(&ins, Op::kXori);
      break;
    case 0x0F:
      Set(&ins, Op::kLui);
      break;
    case 0x10:
      DecodeCop0(&ins);
      break;
    case 0x11:
      DecodeCop1(&ins);
      break;
    case 0x12:
      DecodeCop2(&ins);
      break;  // COP2 / VU0 macro
    case 0x14:
      SetDelay(&ins, Op::kBeql);
      break;
    case 0x15:
      SetDelay(&ins, Op::kBnel);
      break;
    case 0x16:
      SetDelay(&ins, Op::kBlezl);
      break;
    case 0x17:
      SetDelay(&ins, Op::kBgtzl);
      break;
    case 0x18:
      Set(&ins, Op::kDaddi);
      break;
    case 0x19:
      Set(&ins, Op::kDaddiu);
      break;
    case 0x1A:
      Set(&ins, Op::kLdl);
      break;
    case 0x1B:
      Set(&ins, Op::kLdr);
      break;
    case 0x1C:
      DecodeMmi(&ins);
      break;
    case 0x1E:
      Set(&ins, Op::kSq);
      break;
    case 0x1F:
      Set(&ins, Op::kLq);
      break;
    case 0x20:
      Set(&ins, Op::kLb);
      break;
    case 0x21:
      Set(&ins, Op::kLh);
      break;
    case 0x22:
      Set(&ins, Op::kLwl);
      break;
    case 0x23:
      Set(&ins, Op::kLw);
      break;
    case 0x24:
      Set(&ins, Op::kLbu);
      break;
    case 0x25:
      Set(&ins, Op::kLhu);
      break;
    case 0x26:
      Set(&ins, Op::kLwr);
      break;
    case 0x27:
      Set(&ins, Op::kLwu);
      break;
    case 0x28:
      Set(&ins, Op::kSb);
      break;
    case 0x29:
      Set(&ins, Op::kSh);
      break;
    case 0x2A:
      Set(&ins, Op::kSwl);
      break;
    case 0x2B:
      Set(&ins, Op::kSw);
      break;
    case 0x2C:
      Set(&ins, Op::kSdl);
      break;
    case 0x2D:
      Set(&ins, Op::kSdr);
      break;
    case 0x2E:
      Set(&ins, Op::kSwr);
      break;
    case 0x2F:
      Set(&ins, Op::kCache);
      break;
    case 0x30:
      Set(&ins, Op::kUnknown);
      break;  // LL
    case 0x31:
      Set(&ins, Op::kLwc1);
      break;
    case 0x33:
      Set(&ins, Op::kPref);
      break;
    case 0x36:
      Set(&ins, Op::kLqc2);
      break;
    case 0x37:
      Set(&ins, Op::kLd);
      break;
    case 0x39:
      Set(&ins, Op::kSwc1);
      break;
    case 0x3E:
      Set(&ins, Op::kSqc2);
      break;
    case 0x3F:
      Set(&ins, Op::kSd);
      break;
    default:
      Set(&ins, Op::kUnknown);
      break;
  }

  *out = ins;
  return ins.valid;
}

const char *OpName(Op op) {
  switch (op) {
    case Op::kUnknown:
      return "unknown";
    case Op::kNop:
      return "nop";
    case Op::kSll:
      return "sll";
    case Op::kSrl:
      return "srl";
    case Op::kSra:
      return "sra";
    case Op::kSllv:
      return "sllv";
    case Op::kSrlv:
      return "srlv";
    case Op::kSrav:
      return "srav";
    case Op::kJr:
      return "jr";
    case Op::kJalr:
      return "jalr";
    case Op::kMovz:
      return "movz";
    case Op::kMovn:
      return "movn";
    case Op::kSyscall:
      return "syscall";
    case Op::kBreak:
      return "break";
    case Op::kSync:
      return "sync";
    case Op::kMfhi:
      return "mfhi";
    case Op::kMthi:
      return "mthi";
    case Op::kMflo:
      return "mflo";
    case Op::kMtlo:
      return "mtlo";
    case Op::kDsllv:
      return "dsllv";
    case Op::kDsrlv:
      return "dsrlv";
    case Op::kDsrav:
      return "dsrav";
    case Op::kMult:
      return "mult";
    case Op::kMultu:
      return "multu";
    case Op::kDiv:
      return "div";
    case Op::kDivu:
      return "divu";
    case Op::kDmult:
      return "dmult";
    case Op::kDmultu:
      return "dmultu";
    case Op::kDdiv:
      return "ddiv";
    case Op::kDdivu:
      return "ddivu";
    case Op::kAdd:
      return "add";
    case Op::kAddu:
      return "addu";
    case Op::kSub:
      return "sub";
    case Op::kSubu:
      return "subu";
    case Op::kAnd:
      return "and";
    case Op::kOr:
      return "or";
    case Op::kXor:
      return "xor";
    case Op::kNor:
      return "nor";
    case Op::kSlt:
      return "slt";
    case Op::kSltu:
      return "sltu";
    case Op::kDadd:
      return "dadd";
    case Op::kDaddu:
      return "daddu";
    case Op::kDsub:
      return "dsub";
    case Op::kDsubu:
      return "dsubu";
    case Op::kDsll:
      return "dsll";
    case Op::kDsrl:
      return "dsrl";
    case Op::kDsra:
      return "dsra";
    case Op::kDsll32:
      return "dsll32";
    case Op::kDsrl32:
      return "dsrl32";
    case Op::kDsra32:
      return "dsra32";
    case Op::kTge:
      return "tge";
    case Op::kTgeu:
      return "tgeu";
    case Op::kTlt:
      return "tlt";
    case Op::kTltu:
      return "tltu";
    case Op::kTeq:
      return "teq";
    case Op::kTne:
      return "tne";
    case Op::kBltz:
      return "bltz";
    case Op::kBgez:
      return "bgez";
    case Op::kBltzl:
      return "bltzl";
    case Op::kBgezl:
      return "bgezl";
    case Op::kBltzal:
      return "bltzal";
    case Op::kBgezal:
      return "bgezal";
    case Op::kBltzall:
      return "bltzall";
    case Op::kBgezall:
      return "bgezall";
    case Op::kJ:
      return "j";
    case Op::kJal:
      return "jal";
    case Op::kBeq:
      return "beq";
    case Op::kBne:
      return "bne";
    case Op::kBlez:
      return "blez";
    case Op::kBgtz:
      return "bgtz";
    case Op::kBeql:
      return "beql";
    case Op::kBnel:
      return "bnel";
    case Op::kBlezl:
      return "blezl";
    case Op::kBgtzl:
      return "bgtzl";
    case Op::kAddi:
      return "addi";
    case Op::kAddiu:
      return "addiu";
    case Op::kSlti:
      return "slti";
    case Op::kSltiu:
      return "sltiu";
    case Op::kAndi:
      return "andi";
    case Op::kOri:
      return "ori";
    case Op::kXori:
      return "xori";
    case Op::kDaddi:
      return "daddi";
    case Op::kDaddiu:
      return "daddiu";
    case Op::kLui:
      return "lui";
    case Op::kLb:
      return "lb";
    case Op::kLh:
      return "lh";
    case Op::kLwl:
      return "lwl";
    case Op::kLw:
      return "lw";
    case Op::kLbu:
      return "lbu";
    case Op::kLhu:
      return "lhu";
    case Op::kLwr:
      return "lwr";
    case Op::kLwu:
      return "lwu";
    case Op::kSb:
      return "sb";
    case Op::kSh:
      return "sh";
    case Op::kSwl:
      return "swl";
    case Op::kSw:
      return "sw";
    case Op::kSwr:
      return "swr";
    case Op::kLd:
      return "ld";
    case Op::kLdr:
      return "ldr";
    case Op::kLdl:
      return "ldl";
    case Op::kSd:
      return "sd";
    case Op::kSdr:
      return "sdr";
    case Op::kSdl:
      return "sdl";
    case Op::kLq:
      return "lq";
    case Op::kSq:
      return "sq";
    case Op::kPref:
      return "pref";
    case Op::kCache:
      return "cache";
    case Op::kMfc0:
      return "mfc0";
    case Op::kMtc0:
      return "mtc0";
    case Op::kEret:
      return "eret";
    case Op::kEi:
      return "ei";
    case Op::kDi:
      return "di";
    case Op::kTlbr:
      return "tlbr";
    case Op::kTlbwi:
      return "tlbwi";
    case Op::kTlbwr:
      return "tlbwr";
    case Op::kTlbp:
      return "tlbp";
    case Op::kMfc1:
      return "mfc1";
    case Op::kDmfc1:
      return "dmfc1";
    case Op::kCfc1:
      return "cfc1";
    case Op::kMtc1:
      return "mtc1";
    case Op::kDmtc1:
      return "dmtc1";
    case Op::kCtc1:
      return "ctc1";
    case Op::kBc1f:
      return "bc1f";
    case Op::kBc1t:
      return "bc1t";
    case Op::kBc1fl:
      return "bc1fl";
    case Op::kBc1tl:
      return "bc1tl";
    case Op::kFAdd:
      return "add.f";
    case Op::kFSub:
      return "sub.f";
    case Op::kFMul:
      return "mul.f";
    case Op::kFDiv:
      return "div.f";
    case Op::kFSqrt:
      return "sqrt.f";
    case Op::kFAbs:
      return "abs.f";
    case Op::kFMov:
      return "mov.f";
    case Op::kFNeg:
      return "neg.f";
    case Op::kFRoundW:
      return "round.w.f";
    case Op::kFTruncW:
      return "trunc.w.f";
    case Op::kFCeilW:
      return "ceil.w.f";
    case Op::kFFloorW:
      return "floor.w.f";
    case Op::kFCvtS:
      return "cvt.s.f";
    case Op::kFCvtD:
      return "cvt.d.f";
    case Op::kFCvtW:
      return "cvt.w.f";
    case Op::kFCeq:
      return "c.eq.f";
    case Op::kFCle:
      return "c.le.f";
    case Op::kFClt:
      return "c.lt.f";
    case Op::kFCun:
      return "c.un.f";
    case Op::kFCfalse:
      return "c.f.f";
    case Op::kLwc1:
      return "lwc1";
    case Op::kSwc1:
      return "swc1";
    case Op::kLqc2:
      return "lqc2";
    case Op::kSqc2:
      return "sqc2";
    case Op::kQmfc2:
      return "qmfc2";
    case Op::kQmtc2:
      return "qmtc2";
    case Op::kCfc2:
      return "cfc2";
    case Op::kCtc2:
      return "ctc2";
    case Op::kMadd:
      return "madd";
    case Op::kMaddu:
      return "maddu";
    case Op::kMadd1:
      return "madd1";
    case Op::kMaddu1:
      return "maddu1";
    case Op::kMfhi1:
      return "mfhi1";
    case Op::kMthi1:
      return "mthi1";
    case Op::kMflo1:
      return "mflo1";
    case Op::kMtlo1:
      return "mtlo1";
    case Op::kMult1:
      return "mult1";
    case Op::kMultu1:
      return "multu1";
    case Op::kDiv1:
      return "div1";
    case Op::kDivu1:
      return "divu1";
    case Op::kMovci:
      return "movci";
  }
  return "unknown";
}

bool IsBranchOp(Op op) {
  switch (op) {
    case Op::kBeq:
    case Op::kBne:
    case Op::kBlez:
    case Op::kBgtz:
    case Op::kBeql:
    case Op::kBnel:
    case Op::kBlezl:
    case Op::kBgtzl:
    case Op::kBltz:
    case Op::kBgez:
    case Op::kBltzl:
    case Op::kBgezl:
    case Op::kBltzal:
    case Op::kBgezal:
    case Op::kBltzall:
    case Op::kBgezall:
    case Op::kBc1f:
    case Op::kBc1t:
    case Op::kBc1fl:
    case Op::kBc1tl:
      return true;
    default:
      return false;
  }
}

bool IsJumpOp(Op op) {
  return op == Op::kJ || op == Op::kJal || op == Op::kJr || op == Op::kJalr;
}

bool IsLikelyBranch(Op op) {
  switch (op) {
    case Op::kBeql:
    case Op::kBnel:
    case Op::kBlezl:
    case Op::kBgtzl:
    case Op::kBltzl:
    case Op::kBgezl:
    case Op::kBltzall:
    case Op::kBgezall:
    case Op::kBc1fl:
    case Op::kBc1tl:
      return true;
    default:
      return false;
  }
}

bool IsLinkBranch(Op op) {
  switch (op) {
    case Op::kBltzal:
    case Op::kBgezal:
    case Op::kBltzall:
    case Op::kBgezall:
      return true;
    default:
      return false;
  }
}

bool IsBlockTerminator(Op op) {
  return IsBranchOp(op) || IsJumpOp(op) || op == Op::kSyscall ||
         op == Op::kBreak || op == Op::kEret;
}

}  // namespace recomp