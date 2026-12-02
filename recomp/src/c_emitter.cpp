#include "recomp/c_emitter.h"

#include <stdio.h>

#include <algorithm>
#include <map>

namespace recomp {
namespace {

std::string Hex(uint32_t value) {
  char buffer[16];
  snprintf(buffer, sizeof(buffer), "0x%08X", value);
  return std::string(buffer);
}

std::string FunctionName(uint32_t addr) {
  char buffer[32];
  snprintf(buffer, sizeof(buffer), "rc_fn_%08X", addr);
  return std::string(buffer);
}

std::string LabelName(uint32_t addr) {
  char buffer[32];
  snprintf(buffer, sizeof(buffer), "L_%08X", addr);
  return std::string(buffer);
}

std::string Reg(uint32_t reg) {
  return "ctx->gpr[" + std::to_string(reg) + "]";
}

std::string Reg32(uint32_t reg) {
  return "(uint32_t)" + Reg(reg) + ".lo";
}

std::string Reg64(uint32_t reg) {
  return Reg(reg) + ".lo";
}

std::string AddrExpr(const Instruction &ins) {
  return "(uint32_t)(" + Reg64(ins.rs) + " + (uint64_t)(int64_t)(" +
         std::to_string(ins.simm) + "))";
}

std::string Fpr(uint32_t reg) {
  return "ctx->fpr[" + std::to_string(reg) + "]";
}

}  // namespace

CEmitter::CEmitter(const ElfImage &image, const AnalysisResult &analysis,
                   uint32_t entry)
    : image_(image), analysis_(analysis), entry_(entry) {}

void CEmitter::EmitLine(int indent, const std::string &text) {
  out_.append(static_cast<size_t>(indent), ' ');
  out_.append(text);
  out_.push_back('\n');
}

void CEmitter::EmitLabel(uint32_t addr, int indent) {
  EmitLine(indent, LabelName(addr) + ": ;");
}

bool CEmitter::HasLabel(const Function &function, uint32_t addr) const {
  return function.labels.find(addr) != function.labels.end();
}

bool CEmitter::HasFunction(uint32_t addr) const {
  for (const Function &function : analysis_.functions) {
    if (function.start == addr)
      return true;
  }
  return false;
}

std::string CEmitter::FunctionName(uint32_t addr) const {
  return recomp::FunctionName(addr);
}

std::string CEmitter::BranchCondition(const Instruction &ins) const {
  switch (ins.op) {
    case Op::kBeq:
    case Op::kBeql:
      return Reg32(ins.rs) + " == " + Reg32(ins.rt);
    case Op::kBne:
    case Op::kBnel:
      return Reg32(ins.rs) + " != " + Reg32(ins.rt);
    case Op::kBlez:
    case Op::kBlezl:
      return "(int32_t)" + Reg32(ins.rs) + " <= 0";
    case Op::kBgtz:
    case Op::kBgtzl:
      return "(int32_t)" + Reg32(ins.rs) + " > 0";
    case Op::kBltz:
    case Op::kBltzl:
    case Op::kBltzal:
    case Op::kBltzall:
      return "(int32_t)" + Reg32(ins.rs) + " < 0";
    case Op::kBgez:
    case Op::kBgezl:
    case Op::kBgezal:
    case Op::kBgezall:
      return "(int32_t)" + Reg32(ins.rs) + " >= 0";
    case Op::kBc1f:
    case Op::kBc1fl:
      return "((ctx->fcr31 >> 23) & 1u) == 0u";
    case Op::kBc1t:
    case Op::kBc1tl:
      return "((ctx->fcr31 >> 23) & 1u) != 0u";
    default:
      return "0";
  }
}

void CEmitter::EmitBranch(const Function &function, size_t index, int indent) {
  const Instruction &ins = function.instructions[index];
  const std::string cond = BranchCondition(ins);
  const bool likely = IsLikelyBranch(ins.op);
  const bool link = IsLinkBranch(ins.op);
  const uint32_t target = ins.pc + 4u + (static_cast<uint32_t>(ins.simm) << 2);

  char suffix[16];
  snprintf(suffix, sizeof(suffix), "_%08X", ins.pc);
  const std::string cond_var = std::string("rc_cond") + suffix;
  const std::string skip_label = std::string("L_skip") + suffix;

  EmitLine(indent, cond_var + " = " + cond + ";");
  if (link) {
    EmitLine(indent, "rc_gpr_set32(ctx, 31, " + Hex(ins.pc + 8u) + ");");
  }

  const bool have_delay = index + 1 < function.instructions.size() &&
                          function.instructions[index + 1].pc == ins.pc + 4u;

  if (likely && have_delay) {
    EmitLine(indent, "if (!" + cond_var + ") goto " + skip_label + ";");
  }
  if (have_delay) {
    EmitLabel(function.instructions[index + 1].pc, indent);
    EmitInstruction(function.instructions[index + 1], indent);
  }
  if (likely && have_delay) {
    EmitLine(indent, skip_label + ": ;");
  }

  EmitLine(indent, "if (" + cond_var + ") {");
  if (HasLabel(function, target)) {
    EmitLine(indent + 2, "goto " + LabelName(target) + ";");
  } else {
    EmitLine(indent + 2, "ctx->pc = " + Hex(target) + ";");
    EmitLine(indent + 2, "rc_dispatch(ctx, " + Hex(target) + ");");
    EmitLine(indent + 2, "return;");
  }
  EmitLine(indent, "}");
}

void CEmitter::EmitJump(const Function &function, size_t index, int indent) {
  const Instruction &ins = function.instructions[index];
  const bool have_delay = index + 1 < function.instructions.size() &&
                          function.instructions[index + 1].pc == ins.pc + 4u;

  char suffix[16];
  snprintf(suffix, sizeof(suffix), "_%08X", ins.pc);
  const std::string temp_var = std::string("rc_tmp") + suffix;

  if (ins.op == Op::kJ) {
    EmitLine(indent, "ctx->pc = " + Hex(ins.target) + ";");
    if (have_delay) {
      EmitLabel(function.instructions[index + 1].pc, indent);
      EmitInstruction(function.instructions[index + 1], indent);
    }
    if (HasFunction(ins.target)) {
      EmitLine(indent, FunctionName(ins.target) + "(ctx);");
    } else {
      EmitLine(indent, "rc_dispatch(ctx, " + Hex(ins.target) + ");");
    }
    EmitLine(indent, "return;");
  } else if (ins.op == Op::kJal) {
    EmitLine(indent, "rc_gpr_set32(ctx, 31, " + Hex(ins.pc + 8u) + ");");
    EmitLine(indent, "ctx->pc = " + Hex(ins.target) + ";");
    if (have_delay) {
      EmitLabel(function.instructions[index + 1].pc, indent);
      EmitInstruction(function.instructions[index + 1], indent);
    }
    if (HasFunction(ins.target)) {
      EmitLine(indent, FunctionName(ins.target) + "(ctx);");
    } else {
      EmitLine(indent, "rc_dispatch(ctx, " + Hex(ins.target) + ");");
    }
  } else if (ins.op == Op::kJr) {
    EmitLine(indent, temp_var + " = " + Reg32(ins.rs) + ";");
    if (have_delay) {
      EmitLabel(function.instructions[index + 1].pc, indent);
      EmitInstruction(function.instructions[index + 1], indent);
    }
    EmitLine(indent, "ctx->pc = " + temp_var + ";");
    if (ins.rs != 31) {
      EmitLine(indent, "rc_dispatch(ctx, " + temp_var + ");");
    }
    EmitLine(indent, "return;");
  } else {  // JALR
    EmitLine(indent, temp_var + " = " + Reg32(ins.rs) + ";");
    EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rd) + ", " +
                         Hex(ins.pc + 8u) + ");");
    if (have_delay) {
      EmitLabel(function.instructions[index + 1].pc, indent);
      EmitInstruction(function.instructions[index + 1], indent);
    }
    EmitLine(indent, "ctx->pc = " + temp_var + ";");
    EmitLine(indent, "rc_dispatch(ctx, " + temp_var + ");");
    if (ins.rd != 31)
      EmitLine(indent, "return;");
  }
}

void CEmitter::EmitInstruction(const Instruction &ins, int indent) {
  const std::string a = Reg32(ins.rs);
  const std::string b = Reg32(ins.rt);
  const std::string d64 = Reg64(ins.rd);
  const std::string s64 = Reg64(ins.rs);
  const std::string t64 = Reg64(ins.rt);
  const std::string addr = AddrExpr(ins);

  switch (ins.op) {
    case Op::kNop:
    case Op::kSync:
    case Op::kPref:
    case Op::kCache:
    case Op::kTlbr:
    case Op::kTlbwi:
    case Op::kTlbwr:
    case Op::kTlbp:
    case Op::kEi:
    case Op::kDi:
      EmitLine(indent, "/* " + std::string(OpName(ins.op)) + " */");
      return;
    case Op::kSll:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rd) + ", " +
                           b + " << " + std::to_string(ins.sa & 31u) + ");");
      return;
    case Op::kSrl:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rd) + ", " +
                           b + " >> " + std::to_string(ins.sa & 31u) + ");");
      return;
    case Op::kSra:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rd) +
                           ", (uint32_t)((int32_t)" + b + " >> " +
                           std::to_string(ins.sa & 31u) + "));");
      return;
    case Op::kSllv:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rd) + ", " +
                           b + " << (" + a + " & 31u));");
      return;
    case Op::kSrlv:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rd) + ", " +
                           b + " >> (" + a + " & 31u));");
      return;
    case Op::kSrav:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rd) +
                           ", (uint32_t)((int32_t)" + b + " >> (" + a +
                           " & 31u)));");
      return;
    case Op::kAdd:
    case Op::kAddu:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rd) + ", " +
                           a + " + " + b + ");");
      return;
    case Op::kSub:
    case Op::kSubu:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rd) + ", " +
                           a + " - " + b + ");");
      return;
    case Op::kAnd:
      EmitLine(indent, "rc_gpr_set64(ctx, " + std::to_string(ins.rd) + ", " +
                           s64 + " & " + t64 + ");");
      return;
    case Op::kOr:
      EmitLine(indent, "rc_gpr_set64(ctx, " + std::to_string(ins.rd) + ", " +
                           s64 + " | " + t64 + ");");
      return;
    case Op::kXor:
      EmitLine(indent, "rc_gpr_set64(ctx, " + std::to_string(ins.rd) + ", " +
                           s64 + " ^ " + t64 + ");");
      return;
    case Op::kNor:
      EmitLine(indent, "rc_gpr_set64(ctx, " + std::to_string(ins.rd) + ", ~(" +
                           s64 + " | " + t64 + "));");
      return;
    case Op::kSlt:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rd) +
                           ", (int32_t)" + a + " < (int32_t)" + b +
                           " ? 1u : 0u);");
      return;
    case Op::kSltu:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rd) + ", " +
                           a + " < " + b + " ? 1u : 0u);");
      return;
    case Op::kDadd:
    case Op::kDaddu:
      EmitLine(indent, "rc_gpr_set64(ctx, " + std::to_string(ins.rd) + ", " +
                           s64 + " + " + t64 + ");");
      return;
    case Op::kDsub:
    case Op::kDsubu:
      EmitLine(indent, "rc_gpr_set64(ctx, " + std::to_string(ins.rd) + ", " +
                           s64 + " - " + t64 + ");");
      return;
    case Op::kDsll:
      EmitLine(indent, "rc_gpr_set64(ctx, " + std::to_string(ins.rd) + ", " +
                           t64 + " << " + std::to_string(ins.sa & 63u) + ");");
      return;
    case Op::kDsrl:
      EmitLine(indent, "rc_gpr_set64(ctx, " + std::to_string(ins.rd) + ", " +
                           t64 + " >> " + std::to_string(ins.sa & 63u) + ");");
      return;
    case Op::kDsra:
      EmitLine(indent, "rc_gpr_set64(ctx, " + std::to_string(ins.rd) +
                           ", (uint64_t)((int64_t)" + t64 + " >> " +
                           std::to_string(ins.sa & 63u) + "));");
      return;
    case Op::kDsll32:
      EmitLine(indent, "rc_gpr_set64(ctx, " + std::to_string(ins.rd) + ", " +
                           t64 + " << " + std::to_string((ins.sa & 31u) + 32u) +
                           ");");
      return;
    case Op::kDsrl32:
      EmitLine(indent, "rc_gpr_set64(ctx, " + std::to_string(ins.rd) + ", " +
                           t64 + " >> " + std::to_string((ins.sa & 31u) + 32u) +
                           ");");
      return;
    case Op::kDsra32:
      EmitLine(indent, "rc_gpr_set64(ctx, " + std::to_string(ins.rd) +
                           ", (uint64_t)((int64_t)" + t64 + " >> " +
                           std::to_string((ins.sa & 31u) + 32u) + "));");
      return;
    case Op::kDsllv:
      EmitLine(indent, "rc_gpr_set64(ctx, " + std::to_string(ins.rd) + ", " +
                           t64 + " << (" + a + " & 63u));");
      return;
    case Op::kDsrlv:
      EmitLine(indent, "rc_gpr_set64(ctx, " + std::to_string(ins.rd) + ", " +
                           t64 + " >> (" + a + " & 63u));");
      return;
    case Op::kDsrav:
      EmitLine(indent, "rc_gpr_set64(ctx, " + std::to_string(ins.rd) +
                           ", (uint64_t)((int64_t)" + t64 + " >> (" + a +
                           " & 63u)));");
      return;
    case Op::kAddi:
    case Op::kAddiu:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rt) + ", " +
                           a + " + (uint32_t)(int32_t)(" +
                           std::to_string(ins.simm) + "));");
      return;
    case Op::kDaddi:
    case Op::kDaddiu:
      EmitLine(indent, "rc_gpr_set64(ctx, " + std::to_string(ins.rt) + ", " +
                           s64 + " + (uint64_t)(int64_t)(" +
                           std::to_string(ins.simm) + "));");
      return;
    case Op::kSlti:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rt) +
                           ", (int32_t)" + a + " < (int32_t)(" +
                           std::to_string(ins.simm) + ") ? 1u : 0u);");
      return;
    case Op::kSltiu:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rt) + ", " +
                           a + " < (uint32_t)(int32_t)(" +
                           std::to_string(ins.simm) + ") ? 1u : 0u);");
      return;
    case Op::kAndi:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rt) + ", " +
                           a + " & " + std::to_string(ins.imm) + "u);");
      return;
    case Op::kOri:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rt) + ", " +
                           a + " | " + std::to_string(ins.imm) + "u);");
      return;
    case Op::kXori:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rt) + ", " +
                           a + " ^ " + std::to_string(ins.imm) + "u);");
      return;
    case Op::kLui:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rt) + ", " +
                           std::to_string(ins.imm) + "u << 16);");
      return;
    case Op::kMovz:
      EmitLine(indent, "if (" + b + " == 0u) rc_gpr_set64(ctx, " +
                           std::to_string(ins.rd) + ", " + s64 + ");");
      return;
    case Op::kMovn:
      EmitLine(indent, "if (" + b + " != 0u) rc_gpr_set64(ctx, " +
                           std::to_string(ins.rd) + ", " + s64 + ");");
      return;
    case Op::kMfhi:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rd) +
                           ", (uint32_t)ctx->hi.lo);");
      return;
    case Op::kMflo:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rd) +
                           ", (uint32_t)ctx->lo.lo);");
      return;
    case Op::kMthi:
      EmitLine(indent, "ctx->hi.lo = " + s64 + ";");
      EmitLine(indent,
               "ctx->hi.hi = (" + s64 + " & (1ull << 63)) ? ~0ull : 0ull;");
      return;
    case Op::kMtlo:
      EmitLine(indent, "ctx->lo.lo = " + s64 + ";");
      EmitLine(indent,
               "ctx->lo.hi = (" + s64 + " & (1ull << 63)) ? ~0ull : 0ull;");
      return;
    case Op::kMult: {
      EmitLine(indent, "{");
      EmitLine(indent + 2, "const int64_t product = (int64_t)(int32_t)" + a +
                               " * (int64_t)(int32_t)" + b + ";");
      EmitLine(indent + 2, "const uint32_t lo = (uint32_t)(uint64_t)product;");
      EmitLine(indent + 2,
               "const uint32_t hi = (uint32_t)((uint64_t)product >> 32);");
      EmitLine(indent + 2, "ctx->lo.lo = (uint64_t)(int64_t)(int32_t)lo;");
      EmitLine(indent + 2, "ctx->lo.hi = (lo & 0x80000000u) ? ~0ull : 0ull;");
      EmitLine(indent + 2, "ctx->hi.lo = (uint64_t)(int64_t)(int32_t)hi;");
      EmitLine(indent + 2, "ctx->hi.hi = (hi & 0x80000000u) ? ~0ull : 0ull;");
      EmitLine(indent, "}");
      return;
    }
    case Op::kMultu: {
      EmitLine(indent, "{");
      EmitLine(indent + 2, "const uint64_t product = (uint64_t)" + a +
                               " * (uint64_t)" + b + ";");
      EmitLine(indent + 2, "const uint32_t lo = (uint32_t)product;");
      EmitLine(indent + 2, "const uint32_t hi = (uint32_t)(product >> 32);");
      EmitLine(indent + 2, "ctx->lo.lo = lo; ctx->lo.hi = 0;");
      EmitLine(indent + 2, "ctx->hi.lo = hi; ctx->hi.hi = 0;");
      EmitLine(indent, "}");
      return;
    }
    case Op::kDiv: {
      EmitLine(indent, "{");
      EmitLine(indent + 2, "const int32_t dividend = (int32_t)" + a + ";");
      EmitLine(indent + 2, "const int32_t divisor = (int32_t)" + b + ";");
      EmitLine(indent + 2, "int32_t quotient = 0; int32_t remainder = 0;");
      EmitLine(indent + 2, "if (divisor == 0) {");
      EmitLine(indent + 4, "quotient = dividend >= 0 ? -1 : 1;");
      EmitLine(indent + 4, "remainder = dividend;");
      EmitLine(indent + 2,
               "} else if (dividend == INT32_MIN && divisor == -1) {");
      EmitLine(indent + 4, "quotient = INT32_MIN; remainder = 0;");
      EmitLine(indent + 2, "} else {");
      EmitLine(indent + 4, "quotient = dividend / divisor;");
      EmitLine(indent + 4, "remainder = dividend % divisor;");
      EmitLine(indent + 2, "}");
      EmitLine(indent + 2, "ctx->lo.lo = (uint64_t)(int64_t)quotient;");
      EmitLine(indent + 2, "ctx->lo.hi = quotient < 0 ? ~0ull : 0ull;");
      EmitLine(indent + 2, "ctx->hi.lo = (uint64_t)(int64_t)remainder;");
      EmitLine(indent + 2, "ctx->hi.hi = remainder < 0 ? ~0ull : 0ull;");
      EmitLine(indent, "}");
      return;
    }
    case Op::kDivu: {
      EmitLine(indent, "{");
      EmitLine(indent + 2, "const uint32_t dividend = " + a + ";");
      EmitLine(indent + 2, "const uint32_t divisor = " + b + ";");
      EmitLine(indent + 2,
               "const uint32_t quotient = divisor == 0u ? 0xFFFFFFFFu : "
               "dividend / divisor;");
      EmitLine(indent + 2,
               "const uint32_t remainder = divisor == 0u ? dividend : dividend "
               "% divisor;");
      EmitLine(indent + 2, "ctx->lo.lo = quotient; ctx->lo.hi = 0;");
      EmitLine(indent + 2, "ctx->hi.lo = remainder; ctx->hi.hi = 0;");
      EmitLine(indent, "}");
      return;
    }
    case Op::kDmult: {
      EmitLine(indent, "{");
      EmitLine(indent + 2, "const int64_t a = (int64_t)" + s64 + ";");
      EmitLine(indent + 2, "const int64_t b = (int64_t)" + t64 + ";");
      EmitLine(indent + 2, "const int neg = (a < 0) ^ (b < 0);");
      EmitLine(indent + 2,
               "unsigned __int128 ua = a < 0 ? -(unsigned __int128)(uint64_t)a "
               ": (unsigned __int128)(uint64_t)a;");
      EmitLine(indent + 2,
               "unsigned __int128 ub = b < 0 ? -(unsigned __int128)(uint64_t)b "
               ": (unsigned __int128)(uint64_t)b;");
      EmitLine(indent + 2, "unsigned __int128 product = ua * ub;");
      EmitLine(indent + 2, "if (neg) product = ~product + 1u;");
      EmitLine(indent + 2, "ctx->lo.lo = (uint64_t)product;");
      EmitLine(indent + 2, "ctx->hi.lo = (uint64_t)(product >> 64);");
      EmitLine(indent + 2,
               "ctx->lo.hi = (ctx->lo.lo & (1ull << 63)) ? ~0ull : 0ull;");
      EmitLine(indent + 2,
               "ctx->hi.hi = (ctx->hi.lo & (1ull << 63)) ? ~0ull : 0ull;");
      EmitLine(indent, "}");
      return;
    }
    case Op::kDmultu: {
      EmitLine(indent, "{");
      EmitLine(
          indent + 2,
          "const unsigned __int128 product = (unsigned __int128)(uint64_t)" +
              s64 + " * (unsigned __int128)(uint64_t)" + t64 + ";");
      EmitLine(indent + 2, "ctx->lo.lo = (uint64_t)product;");
      EmitLine(indent + 2, "ctx->hi.lo = (uint64_t)(product >> 64);");
      EmitLine(indent + 2, "ctx->lo.hi = 0; ctx->hi.hi = 0;");
      EmitLine(indent, "}");
      return;
    }
    case Op::kDdiv: {
      EmitLine(indent, "{");
      EmitLine(indent + 2, "const int64_t dividend = (int64_t)" + s64 + ";");
      EmitLine(indent + 2, "const int64_t divisor = (int64_t)" + t64 + ";");
      EmitLine(indent + 2, "int64_t quotient = 0; int64_t remainder = 0;");
      EmitLine(indent + 2, "if (divisor == 0) {");
      EmitLine(indent + 4,
               "quotient = dividend >= 0 ? -1 : 1; remainder = dividend;");
      EmitLine(indent + 2,
               "} else if (dividend == INT64_MIN && divisor == -1) {");
      EmitLine(indent + 4, "quotient = INT64_MIN; remainder = 0;");
      EmitLine(indent + 2, "} else {");
      EmitLine(
          indent + 4,
          "quotient = dividend / divisor; remainder = dividend % divisor;");
      EmitLine(indent + 2, "}");
      EmitLine(indent + 2, "ctx->lo.lo = (uint64_t)quotient;");
      EmitLine(indent + 2, "ctx->lo.hi = quotient < 0 ? ~0ull : 0ull;");
      EmitLine(indent + 2, "ctx->hi.lo = (uint64_t)remainder;");
      EmitLine(indent + 2, "ctx->hi.hi = remainder < 0 ? ~0ull : 0ull;");
      EmitLine(indent, "}");
      return;
    }
    case Op::kDdivu: {
      EmitLine(indent, "{");
      EmitLine(indent + 2, "const uint64_t dividend = " + s64 + ";");
      EmitLine(indent + 2, "const uint64_t divisor = " + t64 + ";");
      EmitLine(indent + 2,
               "ctx->lo.lo = divisor == 0 ? ~0ull : dividend / divisor;");
      EmitLine(indent + 2,
               "ctx->hi.lo = divisor == 0 ? dividend : dividend % divisor;");
      EmitLine(indent + 2, "ctx->lo.hi = 0; ctx->hi.hi = 0;");
      EmitLine(indent, "}");
      return;
    }
    case Op::kLb:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rt) +
                           ", (uint32_t)(int32_t)(int8_t)rc_read8(ctx, " +
                           addr + "));");
      return;
    case Op::kLbu:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rt) +
                           ", rc_read8(ctx, " + addr + "));");
      return;
    case Op::kLh:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rt) +
                           ", (uint32_t)(int32_t)(int16_t)rc_read16(ctx, " +
                           addr + "));");
      return;
    case Op::kLhu:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rt) +
                           ", rc_read16(ctx, " + addr + "));");
      return;
    case Op::kLw:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rt) +
                           ", rc_read32(ctx, " + addr + "));");
      return;
    case Op::kLwu:
      EmitLine(indent, "rc_gpr_set64(ctx, " + std::to_string(ins.rt) +
                           ", rc_read32(ctx, " + addr + "));");
      return;
    case Op::kLd:
      EmitLine(indent, "rc_gpr_set64(ctx, " + std::to_string(ins.rt) +
                           ", rc_read64(ctx, " + addr + "));");
      return;
    case Op::kLq:
      EmitLine(indent, "{");
      EmitLine(indent + 2,
               "const RcU128 value = rc_read128(ctx, " + addr + ");");
      if (ins.rt != 0) {
        EmitLine(indent + 2, Reg(ins.rt) + ".lo = value.lo;");
        EmitLine(indent + 2, Reg(ins.rt) + ".hi = value.hi;");
      }
      EmitLine(indent, "}");
      return;
    case Op::kLwl:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rt) +
                           ", rc_load_lwl(ctx, " + addr + ", " + b + "));");
      return;
    case Op::kLwr:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rt) +
                           ", rc_load_lwr(ctx, " + addr + ", " + b + "));");
      return;
    case Op::kLdl:
      EmitLine(indent, "rc_gpr_set64(ctx, " + std::to_string(ins.rt) +
                           ", rc_load_ldl(ctx, " + addr + ", " + t64 + "));");
      return;
    case Op::kLdr:
      EmitLine(indent, "rc_gpr_set64(ctx, " + std::to_string(ins.rt) +
                           ", rc_load_ldr(ctx, " + addr + ", " + t64 + "));");
      return;
    case Op::kSb:
      EmitLine(indent, "rc_write8(ctx, " + addr + ", (uint8_t)" + b + ");");
      return;
    case Op::kSh:
      EmitLine(indent, "rc_write16(ctx, " + addr + ", (uint16_t)" + b + ");");
      return;
    case Op::kSw:
      EmitLine(indent, "rc_write32(ctx, " + addr + ", " + b + ");");
      return;
    case Op::kSd:
      EmitLine(indent, "rc_write64(ctx, " + addr + ", " + t64 + ");");
      return;
    case Op::kSq:
      EmitLine(indent, "{");
      EmitLine(indent + 2, "RcU128 value;");
      EmitLine(indent + 2, "value.lo = " + t64 + ";");
      EmitLine(indent + 2, "value.hi = " + Reg(ins.rt) + ".hi;");
      EmitLine(indent + 2, "rc_write128(ctx, " + addr + ", value);");
      EmitLine(indent, "}");
      return;
    case Op::kSwl:
      EmitLine(indent, "rc_store_swl(ctx, " + addr + ", " + b + ");");
      return;
    case Op::kSwr:
      EmitLine(indent, "rc_store_swr(ctx, " + addr + ", " + b + ");");
      return;
    case Op::kSdl:
      EmitLine(indent, "rc_store_sdl(ctx, " + addr + ", " + t64 + ");");
      return;
    case Op::kSdr:
      EmitLine(indent, "rc_store_sdr(ctx, " + addr + ", " + t64 + ");");
      return;
    case Op::kMfc0:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rt) +
                           ", ctx->cop0[" + std::to_string(ins.rd) + "]);");
      return;
    case Op::kMtc0:
      EmitLine(indent,
               "ctx->cop0[" + std::to_string(ins.rd) + "] = " + b + ";");
      return;
    case Op::kEret:
      EmitLine(indent, "ctx->pc = ctx->cop0[14];");
      EmitLine(indent, "return;");
      return;
    case Op::kMfc1:
    case Op::kDmfc1:
      EmitLine(indent, "rc_gpr_set64(ctx, " + std::to_string(ins.rt) + ", " +
                           Fpr(ins.rd) + ");");
      return;
    case Op::kMtc1:
    case Op::kDmtc1:
      EmitLine(indent, Fpr(ins.rd) + " = " + b + ";");
      return;
    case Op::kCfc1:
      EmitLine(indent,
               "rc_gpr_set32(ctx, " + std::to_string(ins.rt) + ", " +
                   std::string(ins.rd == 31 ? "ctx->fcr31" : "ctx->fcr0") +
                   ");");
      return;
    case Op::kCtc1:
      EmitLine(indent, std::string(ins.rd == 31 ? "ctx->fcr31" : "ctx->fcr0") +
                           " = " + b + ";");
      return;
    case Op::kLwc1:
      EmitLine(indent, Fpr(ins.rt) + " = rc_read32(ctx, " + addr + ");");
      return;
    case Op::kSwc1:
      EmitLine(indent, "rc_write32(ctx, " + addr + ", " + Fpr(ins.rt) + ");");
      return;
    case Op::kLqc2:
      EmitLine(indent, "{");
      EmitLine(indent + 2,
               "const RcU128 value = rc_read128(ctx, " + addr + ");");
      EmitLine(indent + 2,
               "ctx->cop2[" + std::to_string(ins.rt) + "].lo = value.lo;");
      EmitLine(indent + 2,
               "ctx->cop2[" + std::to_string(ins.rt) + "].hi = value.hi;");
      EmitLine(indent, "}");
      return;
    case Op::kSqc2:
      EmitLine(indent, "{");
      EmitLine(indent + 2, "RcU128 value;");
      EmitLine(indent + 2,
               "value.lo = ctx->cop2[" + std::to_string(ins.rt) + "].lo;");
      EmitLine(indent + 2,
               "value.hi = ctx->cop2[" + std::to_string(ins.rt) + "].hi;");
      EmitLine(indent + 2, "rc_write128(ctx, " + addr + ", value);");
      EmitLine(indent, "}");
      return;
    case Op::kQmfc2:
      if (ins.rt != 0) {
        EmitLine(indent, Reg(ins.rt) + ".lo = ctx->cop2[" +
                             std::to_string(ins.rd) + "].lo;");
        EmitLine(indent, Reg(ins.rt) + ".hi = ctx->cop2[" +
                             std::to_string(ins.rd) + "].hi;");
      }
      return;
    case Op::kQmtc2:
      EmitLine(indent,
               "ctx->cop2[" + std::to_string(ins.rd) + "].lo = " + t64 + ";");
      EmitLine(indent, "ctx->cop2[" + std::to_string(ins.rd) +
                           "].hi = " + Reg(ins.rt) + ".hi;");
      return;
    case Op::kCfc2:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rt) +
                           ", ctx->cop2_ctrl[" + std::to_string(ins.rd) +
                           "]);");
      return;
    case Op::kCtc2:
      EmitLine(indent,
               "ctx->cop2_ctrl[" + std::to_string(ins.rd) + "] = " + b + ";");
      return;
    case Op::kFAdd:
    case Op::kFSub:
    case Op::kFMul:
    case Op::kFDiv: {
      if (ins.fmt != 0) {
        EmitLine(indent, "rc_unknown_instruction(ctx, " + Hex(ins.pc) + ", " +
                             Hex(ins.raw) + ");");
        EmitLine(indent, "return;");
        return;
      }
      const char *op = ins.op == Op::kFAdd   ? "+"
                       : ins.op == Op::kFSub ? "-"
                       : ins.op == Op::kFMul ? "*"
                                             : "/";
      EmitLine(indent, Fpr(ins.rd) + " = rc_float_to_bits(rc_float_from_bits(" +
                           Fpr(ins.rs) + ") " + op + " rc_float_from_bits(" +
                           Fpr(ins.rt) + "));");
      return;
    }
    case Op::kFSqrt:
      if (ins.fmt != 0) {
        EmitLine(indent, "rc_unknown_instruction(ctx, " + Hex(ins.pc) + ", " +
                             Hex(ins.raw) + ");");
        EmitLine(indent, "return;");
        return;
      }
      EmitLine(indent, Fpr(ins.rd) +
                           " = rc_float_to_bits(sqrtf(rc_float_from_bits(" +
                           Fpr(ins.rs) + ")));");
      return;
    case Op::kFAbs:
      EmitLine(indent, Fpr(ins.rd) + " = " + Fpr(ins.rs) + " & 0x7FFFFFFFu;");
      return;
    case Op::kFMov:
      EmitLine(indent, Fpr(ins.rd) + " = " + Fpr(ins.rs) + ";");
      return;
    case Op::kFNeg:
      EmitLine(indent, Fpr(ins.rd) + " = " + Fpr(ins.rs) + " ^ 0x80000000u;");
      return;
    case Op::kFCvtS:
      if (ins.fmt == 2) {
        EmitLine(indent, Fpr(ins.rd) + " = rc_float_to_bits((float)(int32_t)" +
                             Fpr(ins.rs) + ");");
      } else if (ins.fmt == 0) {
        EmitLine(indent, Fpr(ins.rd) + " = " + Fpr(ins.rs) + ";");
      } else {
        EmitLine(indent, "rc_unknown_instruction(ctx, " + Hex(ins.pc) + ", " +
                             Hex(ins.raw) + ");");
        EmitLine(indent, "return;");
      }
      return;
    case Op::kFCvtW:
      if (ins.fmt == 0) {
        EmitLine(indent,
                 Fpr(ins.rd) +
                     " = (uint32_t)rc_float_to_int32(rc_float_from_bits(" +
                     Fpr(ins.rs) + "));");
      } else {
        EmitLine(indent, "rc_unknown_instruction(ctx, " + Hex(ins.pc) + ", " +
                             Hex(ins.raw) + ");");
        EmitLine(indent, "return;");
      }
      return;
    case Op::kFTruncW:
      if (ins.fmt == 0) {
        EmitLine(indent,
                 Fpr(ins.rd) +
                     " = (uint32_t)rc_float_to_int32(rc_float_from_bits(" +
                     Fpr(ins.rs) + "));");
      } else {
        EmitLine(indent, "rc_unknown_instruction(ctx, " + Hex(ins.pc) + ", " +
                             Hex(ins.raw) + ");");
        EmitLine(indent, "return;");
      }
      return;
    case Op::kFRoundW:
    case Op::kFCeilW:
    case Op::kFFloorW: {
      if (ins.fmt != 0) {
        EmitLine(indent, "rc_unknown_instruction(ctx, " + Hex(ins.pc) + ", " +
                             Hex(ins.raw) + ");");
        EmitLine(indent, "return;");
        return;
      }
      const char *fn = ins.op == Op::kFRoundW  ? "roundf"
                       : ins.op == Op::kFCeilW ? "ceilf"
                                               : "floorf";
      EmitLine(indent, Fpr(ins.rd) + " = (uint32_t)rc_float_to_int32(" + fn +
                           "(rc_float_from_bits(" + Fpr(ins.rs) + ")));");
      return;
    }
    case Op::kFCvtD:
      EmitLine(indent, "rc_unknown_instruction(ctx, " + Hex(ins.pc) + ", " +
                           Hex(ins.raw) + ");");
      EmitLine(indent, "return;");
      return;
    case Op::kFCeq:
    case Op::kFCle:
    case Op::kFClt:
    case Op::kFCun:
    case Op::kFCfalse: {
      if (ins.fmt != 0) {
        EmitLine(indent, "rc_unknown_instruction(ctx, " + Hex(ins.pc) + ", " +
                             Hex(ins.raw) + ");");
        EmitLine(indent, "return;");
        return;
      }
      std::string condition;
      if (ins.op == Op::kFCeq) {
        condition = "a == b";
      } else if (ins.op == Op::kFCle) {
        condition = "a <= b";
      } else if (ins.op == Op::kFClt) {
        condition = "a < b";
      } else if (ins.op == Op::kFCun) {
        condition = "(a != a) || (b != b)";
      } else {
        condition = "0";
      }
      EmitLine(indent, "{");
      EmitLine(indent + 2,
               "const float a = rc_float_from_bits(" + Fpr(ins.rs) + ");");
      EmitLine(indent + 2,
               "const float b = rc_float_from_bits(" + Fpr(ins.rt) + ");");
      EmitLine(indent + 2, "if (" + condition + ") ctx->fcr31 |= (1u << 23);");
      EmitLine(indent + 2, "else ctx->fcr31 &= ~(1u << 23);");
      EmitLine(indent, "}");
      return;
    }
    case Op::kMadd:
    case Op::kMaddu: {
      const bool is_signed = ins.op == Op::kMadd;
      EmitLine(indent, "{");
      if (is_signed) {
        EmitLine(indent + 2, "const int64_t product = (int64_t)(int32_t)" + a +
                                 " * (int64_t)(int32_t)" + b + ";");
        EmitLine(indent + 2,
                 "const uint64_t acc = ((uint64_t)(uint32_t)ctx->hi.lo << 32) "
                 "| (uint32_t)ctx->lo.lo;");
        EmitLine(indent + 2,
                 "const uint64_t result = acc + (uint64_t)product;");
      } else {
        EmitLine(indent + 2, "const uint64_t product = (uint64_t)" + a +
                                 " * (uint64_t)" + b + ";");
        EmitLine(indent + 2,
                 "const uint64_t acc = ((uint64_t)(uint32_t)ctx->hi.lo << 32) "
                 "| (uint32_t)ctx->lo.lo;");
        EmitLine(indent + 2, "const uint64_t result = acc + product;");
      }
      EmitLine(indent + 2, "const uint32_t lo = (uint32_t)result;");
      EmitLine(indent + 2, "const uint32_t hi = (uint32_t)(result >> 32);");
      EmitLine(indent + 2, "ctx->lo.lo = (uint64_t)(int64_t)(int32_t)lo;");
      EmitLine(indent + 2, "ctx->lo.hi = (lo & 0x80000000u) ? ~0ull : 0ull;");
      EmitLine(indent + 2, "ctx->hi.lo = (uint64_t)(int64_t)(int32_t)hi;");
      EmitLine(indent + 2, "ctx->hi.hi = (hi & 0x80000000u) ? ~0ull : 0ull;");
      EmitLine(indent, "}");
      return;
    }
    case Op::kMfhi1:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rd) +
                           ", (uint32_t)ctx->hi.hi);");
      return;
    case Op::kMflo1:
      EmitLine(indent, "rc_gpr_set32(ctx, " + std::to_string(ins.rd) +
                           ", (uint32_t)ctx->lo.hi);");
      return;
    case Op::kMthi1:
      EmitLine(indent, "ctx->hi.hi = " + s64 + ";");
      return;
    case Op::kMtlo1:
      EmitLine(indent, "ctx->lo.hi = " + s64 + ";");
      return;
    case Op::kMult1:
    case Op::kMultu1:
    case Op::kDiv1:
    case Op::kDivu1:
    case Op::kMadd1:
    case Op::kMaddu1:
      // The R5900 has a second 64-bit HI/LO pair. The context currently
      // stores HI in hi.lo/hi.hi; these operations are left as a safe trap
      // until the MMI stage is implemented.
      EmitLine(indent, "rc_unknown_instruction(ctx, " + Hex(ins.pc) + ", " +
                           Hex(ins.raw) + ");");
      EmitLine(indent, "return;");
      return;
    case Op::kSyscall:
      EmitLine(indent, "rc_syscall(ctx, " +
                           std::to_string((ins.raw >> 6) & 0xFFFFFu) + "u);");
      EmitLine(indent, "if (ctx->halted) return;");
      return;
    case Op::kBreak:
      EmitLine(indent, "rc_unknown_instruction(ctx, " + Hex(ins.pc) + ", " +
                           Hex(ins.raw) + ");");
      EmitLine(indent, "return;");
      return;
    case Op::kTge:
    case Op::kTgeu:
    case Op::kTlt:
    case Op::kTltu:
    case Op::kTeq:
    case Op::kTne: {
      std::string condition;
      if (ins.op == Op::kTge)
        condition = "(int64_t)" + s64 + " >= (int64_t)" + t64;
      if (ins.op == Op::kTgeu)
        condition = s64 + " >= " + t64;
      if (ins.op == Op::kTlt)
        condition = "(int64_t)" + s64 + " < (int64_t)" + t64;
      if (ins.op == Op::kTltu)
        condition = s64 + " < " + t64;
      if (ins.op == Op::kTeq)
        condition = s64 + " == " + t64;
      if (ins.op == Op::kTne)
        condition = s64 + " != " + t64;
      EmitLine(indent, "if (" + condition + ") {");
      EmitLine(indent + 2, "rc_unknown_instruction(ctx, " + Hex(ins.pc) + ", " +
                               Hex(ins.raw) + ");");
      EmitLine(indent + 2, "return;");
      EmitLine(indent, "}");
      return;
    }
    case Op::kUnknown:
    case Op::kMovci:
    default:
      EmitLine(indent, "rc_unknown_instruction(ctx, " + Hex(ins.pc) + ", " +
                           Hex(ins.raw) + ");");
      EmitLine(indent, "return;");
      return;
  }
}

bool CEmitter::Emit(const std::string &path, std::string *error) {
  out_.clear();
  EmitLine(0, "/* Generated by downhill-recomp. Do not edit.");
  EmitLine(
      0,
      " * Game-derived output: never commit, upload, or print this file. */");
  EmitLine(0, "#include <math.h>");
  EmitLine(0, "#include <stdint.h>");
  EmitLine(0, "#include \"runtime/runtime.h\"");
  EmitLine(0, "");

  for (const Function &function : analysis_.functions) {
    EmitLine(0, "static void " + FunctionName(function.start) +
                    "(CpuContext* ctx);");
  }
  EmitLine(0, "");

  // Segment payloads. Only file-backed bytes are emitted; the rest of a
  // PT_LOAD (BSS) is already zero in the runtime's RAM.
  for (size_t i = 0; i < image_.segments.size(); ++i) {
    const ElfSegment &segment = image_.segments[i];
    if (segment.filesz == 0)
      continue;
    EmitLine(0, "static const uint8_t rc_segment_" + std::to_string(i) + "[" +
                    std::to_string(segment.filesz) + "] = {");
    std::string line;
    for (uint32_t j = 0; j < segment.filesz; ++j) {
      if (j % 16 == 0)
        line = "   ";
      char byte[8];
      snprintf(byte, sizeof(byte), " 0x%02X,", segment.data[j]);
      line += byte;
      if (j % 16 == 15 || j + 1 == segment.filesz) {
        EmitLine(0, line);
      }
    }
    EmitLine(0, "};");
  }
  EmitLine(0, "");

  EmitLine(0, "int rc_generated_load_image(RcMemory* memory) {");
  for (size_t i = 0; i < image_.segments.size(); ++i) {
    const ElfSegment &segment = image_.segments[i];
    if (segment.filesz == 0)
      continue;
    EmitLine(2, "if (rc_memory_load(memory, " + Hex(segment.vaddr) +
                    ", rc_segment_" + std::to_string(i) + ", " +
                    std::to_string(segment.filesz) + "u) != 0) return -1;");
  }
  EmitLine(2, "return 0;");
  EmitLine(0, "}");
  EmitLine(0, "");

  for (const Function &function : analysis_.functions) {
    EmitLine(0, "static void " + FunctionName(function.start) +
                    "(CpuContext* ctx) {");
    for (const Instruction &ins : function.instructions) {
      char suffix[16];
      snprintf(suffix, sizeof(suffix), "_%08X", ins.pc);
      if (IsBranchOp(ins.op)) {
        EmitLine(2, std::string("int rc_cond") + suffix + " = 0;");
      }
      if (ins.op == Op::kJr || ins.op == Op::kJalr) {
        EmitLine(2, std::string("uint32_t rc_tmp") + suffix + " = 0u;");
      }
    }
    EmitLine(2, "switch (ctx->pc) {");
    for (uint32_t label : function.entry_labels) {
      EmitLine(4, "case " + Hex(label) + "u: goto " + LabelName(label) + ";");
    }
    EmitLine(4, "default: rc_bad_indirect(ctx, ctx->pc); return;");
    EmitLine(2, "}");
    for (size_t i = 0; i < function.instructions.size(); ++i) {
      const Instruction &ins = function.instructions[i];
      EmitLabel(ins.pc, 2);
      if (IsBranchOp(ins.op)) {
        EmitBranch(function, i, 2);
        if (i + 1 < function.instructions.size() &&
            function.instructions[i + 1].pc == ins.pc + 4u) {
          ++i;
        }
      } else if (IsJumpOp(ins.op)) {
        EmitJump(function, i, 2);
        if (i + 1 < function.instructions.size() &&
            function.instructions[i + 1].pc == ins.pc + 4u) {
          ++i;
        }
      } else {
        EmitInstruction(ins, 2);
      }
    }
    EmitLine(2, "ctx->pc = " + Hex(function.end) + ";");
    EmitLine(2, "return;");
    EmitLine(0, "}");
    EmitLine(0, "");
  }

  if (analysis_.functions.empty()) {
    EmitLine(
        0, "static const RcGeneratedFunction rc_functions[1] = {{0u, 0u, 0}};");
    EmitLine(0, "const RcGeneratedImage rc_generated_image = {" + Hex(entry_) +
                    ", rc_functions, 0u};");
  } else {
    EmitLine(0, "static const RcGeneratedFunction rc_functions[] = {");
    for (const Function &function : analysis_.functions) {
      EmitLine(2, "{" + Hex(function.start) + "u, " + Hex(function.end) +
                      "u, " + FunctionName(function.start) + "},");
    }
    EmitLine(0, "};");
    EmitLine(0, "const RcGeneratedImage rc_generated_image = {" + Hex(entry_) +
                    ", rc_functions, " +
                    std::to_string(analysis_.functions.size()) + "u};");
  }
  EmitLine(0, "");

  FILE *file = fopen(path.c_str(), "wb");
  if (file == nullptr) {
    *error = "cannot open output file";
    return false;
  }
  const size_t written = fwrite(out_.data(), 1, out_.size(), file);
  const bool ok = written == out_.size() && fclose(file) == 0;
  if (!ok) {
    *error = "failed while writing output file";
    return false;
  }
  return true;
}

}  // namespace recomp