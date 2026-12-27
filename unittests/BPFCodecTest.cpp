//===- BPFCodecTest.cpp - BPF image codec unit tests -----------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/BPF/BPFCodec.h"

#include "Dialect/BPF/BPFDialect.h"
#include "Dialect/BPF/BPFEncoding.h"

#include "gtest/gtest.h"

#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Diagnostics.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/Parser/Parser.h"

#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/StringSet.h"

// Golden field-placement vectors go through the kernel uapi opcode tables
// and the struct bpf_insn field layout (issue #46, E3), not through
// hand-written constants.
#include <linux/bpf.h>
#include <linux/bpf_common.h>

#include <cstring>
#include <iterator>
#include <optional>
#include <random>
#include <string>
#include <vector>

using namespace mlir;

namespace bpf = mlir::mutator::bpf;

namespace {
struct bpf_insn mkInsn(uint8_t code, uint8_t dst = 0, uint8_t src = 0,
                       int16_t off = 0, int32_t imm = 0) {
  struct bpf_insn insn;
  std::memset(&insn, 0, sizeof(insn));
  insn.code = code;
  insn.dst_reg = dst;
  insn.src_reg = src;
  insn.off = off;
  insn.imm = imm;
  return insn;
}

std::vector<uint8_t> insnBytes(const struct bpf_insn &insn) {
  std::vector<uint8_t> bytes(8);
  std::memcpy(bytes.data(), &insn, 8);
  return bytes;
}

std::vector<uint8_t> concat(std::vector<uint8_t> a, std::vector<uint8_t> b) {
  a.insert(a.end(), b.begin(), b.end());
  return a;
}

template <typename... Rest>
std::vector<uint8_t> concat(std::vector<uint8_t> a, std::vector<uint8_t> b,
                            Rest... rest) {
  return concat(concat(std::move(a), std::move(b)), std::move(rest)...);
}

struct CodecContext {
  MLIRContext context;
  CodecContext() {
    context.getOrLoadDialect<bpf::BPFDialect>();
    context.getDiagEngine().registerHandler(
        [](Diagnostic &diag) { llvm::errs() << "DIAG: " << diag << "\n"; });
  }
  MLIRContext *get() { return &context; }
};

// Decodes and destroys nothing: the caller owns the returned detached
// module and must destroy it.
FailureOr<bpf::ModuleOp>
decode(CodecContext &cc, const std::vector<uint8_t> &bytes, unsigned cpu = 4) {
  return bpf::decodeImage(cc.get(), UnknownLoc::get(cc.get()), bytes, cpu);
}

// Decodes expecting failure; returns the classified reason.
std::optional<bpf::CodecFailure> decodeFail(CodecContext &cc,
                                            const std::vector<uint8_t> &bytes,
                                            unsigned cpu = 4) {
  bpf::CodecFailure f;
  if (succeeded(bpf::decodeImage(cc.get(), UnknownLoc::get(cc.get()), bytes,
                                 cpu, &f)))
    return std::nullopt;
  return f;
}

bpf::FuncOp onlyFunc(bpf::ModuleOp module) {
  for (Operation &op : module.getBody().getOps())
    if (auto f = dyn_cast<bpf::FuncOp>(op))
      return f;
  return {};
}

Operation *firstInst(bpf::ModuleOp module) {
  return &onlyFunc(module).getBody().front().front();
}

int64_t attrInt(Operation *op, StringRef name) {
  auto attr = op->getAttrOfType<IntegerAttr>(name);
  return attr ? attr.getValue().getSExtValue() : -1;
}

void expectInst(Operation *op, StringRef name,
                std::vector<std::pair<StringRef, int64_t>> attrs) {
  EXPECT_EQ(op->getName().getStringRef(), name);
  for (auto [field, value] : attrs)
    EXPECT_EQ(attrInt(op, field), value) << "field " << field.str();
}

bool encodeRoundTrips(bpf::ModuleOp module, const std::vector<uint8_t> &bytes) {
  auto encoded = bpf::encodeImage(module);
  if (failed(encoded))
    return false;
  return std::vector<uint8_t>(encoded->begin(), encoded->end()) == bytes;
}

// Structural equality: same block count, per op the same name, the same
// encoding fields and the same successor structure.
bool structurallyEqual(bpf::ModuleOp a, bpf::ModuleOp b) {
  bpf::FuncOp fa = onlyFunc(a);
  bpf::FuncOp fb = onlyFunc(b);
  if (!fa || !fb)
    return false;
  DenseMap<Block *, unsigned> ia, ib;
  unsigned k = 0;
  for (Block &block : fa.getBody())
    ia[&block] = k++;
  k = 0;
  for (Block &block : fb.getBody())
    ib[&block] = k++;
  if (ia.size() != ib.size())
    return false;
  for (auto [blockA, blockB] : llvm::zip(fa.getBody(), fb.getBody())) {
    if (std::distance(blockA.begin(), blockA.end()) !=
        std::distance(blockB.begin(), blockB.end()))
      return false;
    for (auto [opA, opB] : llvm::zip(blockA, blockB)) {
      if (opA.getName() != opB.getName())
        return false;
      if (opA.getNumSuccessors() != opB.getNumSuccessors())
        return false;
      for (unsigned s = 0; s < opA.getNumSuccessors(); ++s)
        if (ia[opA.getSuccessor(s)] != ib[opB.getSuccessor(s)])
          return false;
      for (NamedAttribute attr : opA.getAttrs()) {
        Attribute other = opB.getAttr(attr.getName());
        if (!other || attr.getValue() != other)
          return false;
      }
    }
  }
  return true;
}

OwningOpRef<ModuleOp> parseText(CodecContext &cc, const std::string &text) {
  return parseSourceString<ModuleOp>(text, cc.get());
}

// Parses a per-op module (cpu = 4 admits everything) used by the
// completeness sweep: the op sits in the entry block, plain forms fall
// through through an explicit ja, jumps and exit terminate themselves.
OwningOpRef<ModuleOp> parseOneOp(CodecContext &cc, const std::string &line,
                                 bool hasTailBlock, bool hasJaLine) {
  std::string text = "builtin.module {\n"
                     "  bpf.module @prog cpu = 4 {\n"
                     "    bpf.func @main {\n"
                     "    ^bb0:\n"
                     "      " +
                     line + "\n";
  if (hasJaLine)
    text += "      bpf.ja ^bb1\n";
  if (hasTailBlock)
    text += "    ^bb1:\n"
            "      bpf.exit\n";
  text += "    }\n  }\n}\n";
  return parseText(cc, text);
}

bpf::ModuleOp bpModule(OwningOpRef<ModuleOp> &parsed) {
  return cast<bpf::ModuleOp>(parsed->getBody()->front());
}
} // namespace

//===----------------------------------------------------------------------===//
// Golden field-placement vectors against the uapi opcode tables.
//===----------------------------------------------------------------------===//

TEST(BPFCodecGoldenTest, FieldPlacementPerForm) {
  CodecContext cc;
  struct Golden {
    const char *name;
    unsigned blocks;
    std::vector<uint8_t> bytes;
    std::vector<std::pair<StringRef, int64_t>> attrs;
  };
  std::vector<Golden> goldens = {
      // ALU64: BPF_ALU64 | op | BPF_K / BPF_X.
      {"bpf.mov64.ri",
       1,
       concat(insnBytes(mkInsn(BPF_ALU64 | BPF_MOV | BPF_K, 1, 0, 0, 42)),
              insnBytes(mkInsn(BPF_JMP | BPF_EXIT))),
       {{"dst", 1}, {"imm", 42}}},
      {"bpf.mov64.rr",
       1,
       concat(insnBytes(mkInsn(BPF_ALU64 | BPF_MOV | BPF_X, 2, 1)),
              insnBytes(mkInsn(BPF_JMP | BPF_EXIT))),
       {{"dst", 2}, {"src", 1}}},
      {"bpf.add64.rr",
       1,
       concat(insnBytes(mkInsn(BPF_ALU64 | BPF_ADD | BPF_X, 3, 1)),
              insnBytes(mkInsn(BPF_JMP | BPF_EXIT))),
       {{"dst", 3}, {"src", 1}}},
      {"bpf.add64.ri",
       1,
       concat(insnBytes(mkInsn(BPF_ALU64 | BPF_ADD | BPF_K, 3, 0, 0, -1)),
              insnBytes(mkInsn(BPF_JMP | BPF_EXIT))),
       {{"dst", 3}, {"imm", -1}}},
      {"bpf.neg64.r",
       1,
       concat(insnBytes(mkInsn(BPF_ALU64 | 0x80 /* BPF_NEG */, 5)),
              insnBytes(mkInsn(BPF_JMP | BPF_EXIT))),
       {{"dst", 5}}},
      // ALU32: BPF_ALU | op | BPF_K / BPF_X.
      {"bpf.add32.ri",
       1,
       concat(insnBytes(mkInsn(BPF_ALU | BPF_ADD | BPF_K, 1, 0, 0, 7)),
              insnBytes(mkInsn(BPF_JMP | BPF_EXIT))),
       {{"dst", 1}, {"imm", 7}}},
      {"bpf.add32.rr",
       1,
       concat(insnBytes(mkInsn(BPF_ALU | BPF_ADD | BPF_X, 1, 2)),
              insnBytes(mkInsn(BPF_JMP | BPF_EXIT))),
       {{"dst", 1}, {"src", 2}}},
      // Memory: BPF_LDX / BPF_ST / BPF_STX | size | BPF_MEM.
      {"bpf.ldxw.rr",
       1,
       concat(insnBytes(mkInsn(BPF_LDX | BPF_W | BPF_MEM, 4, 10, -8)),
              insnBytes(mkInsn(BPF_JMP | BPF_EXIT))),
       {{"dst", 4}, {"src", 10}, {"off", -8}}},
      {"bpf.stxdw.rr",
       1,
       concat(insnBytes(mkInsn(BPF_STX | BPF_DW | BPF_MEM, 10, 3, -16)),
              insnBytes(mkInsn(BPF_JMP | BPF_EXIT))),
       {{"dst", 10}, {"src", 3}, {"off", -16}}},
      {"bpf.stw.ri",
       1,
       concat(insnBytes(mkInsn(BPF_ST | BPF_W | BPF_MEM, 10, 0, -4, 1)),
              insnBytes(mkInsn(BPF_JMP | BPF_EXIT))),
       {{"dst", 10}, {"off", -4}, {"imm", 1}}},
      // LDDW: one op, two slots; the 64-bit immediate splits low then high.
      {"bpf.lddw",
       1,
       concat(concat(insnBytes(mkInsn(BPF_LD | BPF_DW | BPF_IMM, 2, 0, 0,
                                      -2003195205)),
                     insnBytes(mkInsn(0, 0, 0, 0, 0x11223344))),
              insnBytes(mkInsn(BPF_JMP | BPF_EXIT))),
       {{"dst", 2}, {"imm", 0x112233448899aabbLL}}},
      // JMP.
      {"bpf.call",
       1,
       concat(insnBytes(mkInsn(BPF_JMP | BPF_CALL, 0, 0, 0, 6)),
              insnBytes(mkInsn(BPF_JMP | BPF_EXIT))),
       {{"imm", 6}}},
      {"bpf.exit", 1, insnBytes(mkInsn(BPF_JMP | BPF_EXIT)), {}},
      // Conditional jumps carry a fallthrough, so the golden image is the
      // jump plus the exit it targets (off = 0: target the next slot).
      {"bpf.jeq64.rr",
       2,
       concat(insnBytes(mkInsn(BPF_JMP | BPF_JEQ | BPF_X, 1, 2)),
              insnBytes(mkInsn(BPF_JMP | BPF_EXIT))),
       {{"dst", 1}, {"src", 2}}},
      {"bpf.jne64.ri",
       2,
       concat(insnBytes(mkInsn(BPF_JMP | BPF_JNE | BPF_K, 1, 0, 0, 0)),
              insnBytes(mkInsn(BPF_JMP | BPF_EXIT))),
       {{"dst", 1}, {"imm", 0}}},
  };

  for (const Golden &golden : goldens) {
    auto module = decode(cc, golden.bytes);
    ASSERT_TRUE(succeeded(module)) << "case " << golden.name;
    EXPECT_EQ(onlyFunc(*module).getBody().getBlocks().size(), golden.blocks)
        << "case " << golden.name;
    expectInst(firstInst(*module), golden.name, golden.attrs);
    EXPECT_TRUE(encodeRoundTrips(*module, golden.bytes))
        << "case " << golden.name;
    (*module)->destroy();
  }
}

TEST(BPFCodecGoldenTest, CpuGating) {
  CodecContext cc;
  std::vector<uint8_t> jsgt =
      concat(insnBytes(mkInsn(BPF_JMP | BPF_JSGT | BPF_K, 1, 0, 0, 0)),
             insnBytes(mkInsn(BPF_JMP | BPF_EXIT)));
  std::vector<uint8_t> jeq32 =
      concat(insnBytes(mkInsn(BPF_JMP32 | BPF_JEQ | BPF_K, 1, 0, 0, 0)),
             insnBytes(mkInsn(BPF_JMP | BPF_EXIT)));

  // A v3-gated signed compare rejects at cpu v1 and lifts at v3.
  auto fail = decodeFail(cc, jsgt, 1);
  ASSERT_TRUE(fail);
  EXPECT_EQ(fail->reason, bpf::CodecError::Verify);
  auto ok = decode(cc, jsgt, 3);
  ASSERT_TRUE(succeeded(ok));
  (*ok)->destroy();

  // A jmp32 compare rejects at v1 and lifts at v2.
  fail = decodeFail(cc, jeq32, 1);
  ASSERT_TRUE(fail);
  EXPECT_EQ(fail->reason, bpf::CodecError::Verify);
  ok = decode(cc, jeq32, 2);
  ASSERT_TRUE(succeeded(ok));
  (*ok)->destroy();

  // cpu itself must be v1-v4.
  EXPECT_TRUE(decodeFail(cc, jsgt, 0));
  EXPECT_TRUE(decodeFail(cc, jsgt, 5));
}

//===----------------------------------------------------------------------===//
// Classified failures.
//===----------------------------------------------------------------------===//

TEST(BPFCodecFailureTest, Classes) {
  CodecContext cc;
  // BadLength: empty, partial slot, lddw without its continuation.
  auto fail = decodeFail(cc, {});
  EXPECT_EQ(fail->reason, bpf::CodecError::BadLength);
  fail = decodeFail(cc, {1, 2, 3, 4});
  EXPECT_EQ(fail->reason, bpf::CodecError::BadLength);
  fail = decodeFail(cc, concat(insnBytes(mkInsn(BPF_JMP | BPF_EXIT)),
                               insnBytes(mkInsn(BPF_LD | BPF_DW | BPF_IMM))));
  EXPECT_EQ(fail->reason, bpf::CodecError::BadLength);

  // UnsupportedOpcode: pseudo-call source nibble, ALU64 0x8f.
  fail =
      decodeFail(cc, insnBytes(mkInsn(BPF_JMP | BPF_CALL | BPF_X, 0, 0, 0, 1)));
  EXPECT_EQ(fail->reason, bpf::CodecError::UnsupportedOpcode);
  EXPECT_EQ(fail->slot, 0u);
  fail = decodeFail(cc, insnBytes(mkInsn(0x8f)));
  EXPECT_EQ(fail->reason, bpf::CodecError::UnsupportedOpcode);

  // NonCanonical: fields a form does not carry must be zero.
  fail = decodeFail(cc, insnBytes(mkInsn(BPF_JMP | BPF_EXIT, 0, 0, 0, 1)));
  EXPECT_EQ(fail->reason, bpf::CodecError::NonCanonical);
  fail = decodeFail(cc, insnBytes(mkInsn(BPF_JMP | BPF_EXIT, 3)));
  EXPECT_EQ(fail->reason, bpf::CodecError::NonCanonical);
  fail = decodeFail(cc, insnBytes(mkInsn(BPF_JMP | BPF_CALL, 0, 0, 4, 1)));
  EXPECT_EQ(fail->reason, bpf::CodecError::NonCanonical);
  fail = decodeFail(cc,
                    insnBytes(mkInsn(BPF_ALU64 | BPF_ADD | BPF_K, 1, 1, 0, 1)));
  EXPECT_EQ(fail->reason, bpf::CodecError::NonCanonical);
  fail = decodeFail(cc, concat(insnBytes(mkInsn(BPF_LD | BPF_DW | BPF_IMM, 2)),
                               insnBytes(mkInsn(0, 1, 0, 0, 0))));
  EXPECT_EQ(fail->reason, bpf::CodecError::NonCanonical);
  EXPECT_EQ(fail->slot, 1u);

  // BadJump: past the end, before the start, into an lddw continuation,
  // fallthrough outside the image.
  fail = decodeFail(cc, insnBytes(mkInsn(BPF_JMP | BPF_JA, 0, 0, 5)));
  EXPECT_EQ(fail->reason, bpf::CodecError::BadJump);
  fail = decodeFail(cc, insnBytes(mkInsn(BPF_JMP | BPF_JA, 0, 0, -5)));
  EXPECT_EQ(fail->reason, bpf::CodecError::BadJump);
  fail = decodeFail(cc, concat(insnBytes(mkInsn(BPF_JMP | BPF_JA, 0, 0, -1)),
                               insnBytes(mkInsn(BPF_JMP | BPF_EXIT))));
  EXPECT_EQ(fail->reason, bpf::CodecError::BadJump); // entry edge
  fail = decodeFail(
      cc, concat(insnBytes(mkInsn(BPF_JMP | BPF_JA, 0, 0, 2)),
                 concat(insnBytes(mkInsn(BPF_LD | BPF_DW | BPF_IMM, 2)),
                        insnBytes(mkInsn(0)))));
  EXPECT_EQ(fail->reason, bpf::CodecError::BadJump);
  fail =
      decodeFail(cc, insnBytes(mkInsn(BPF_JMP | BPF_JEQ | BPF_K, 1, 0, 0, 0)));
  EXPECT_EQ(fail->reason, bpf::CodecError::BadJump);

  // MissingTerminator: a block falls off the end, and a fallthrough block
  // that runs into a jump target has no terminator to end it with.
  fail = decodeFail(
      cc, concat(insnBytes(mkInsn(BPF_ALU64 | BPF_MOV | BPF_K, 1, 0, 0, 1)),
                 insnBytes(mkInsn(BPF_ALU64 | BPF_MOV | BPF_K, 1, 0, 0, 2))));
  EXPECT_EQ(fail->reason, bpf::CodecError::MissingTerminator);
  fail = decodeFail(
      cc,
      concat(concat(insnBytes(mkInsn(BPF_JMP | BPF_JA, 0, 0, 1)),
                    insnBytes(mkInsn(BPF_ALU64 | BPF_MOV | BPF_K, 1, 0, 0, 1))),
             insnBytes(mkInsn(BPF_JMP | BPF_EXIT))));
  EXPECT_EQ(fail->reason, bpf::CodecError::MissingTerminator);
  EXPECT_EQ(fail->slot, 1u);

  // Verify: the structural verifier rejects cpu-gated ops (see CpuGating);
  // bad cpu values reject up front.
  EXPECT_TRUE(decodeFail(cc, insnBytes(mkInsn(BPF_JMP | BPF_EXIT)), 0));
  EXPECT_TRUE(decodeFail(cc, insnBytes(mkInsn(BPF_JMP | BPF_EXIT)), 5));
}

//===----------------------------------------------------------------------===//
// Round-trip: encode(decode(bytes)) == bytes and decode(encode(op))
// structurally equals op.
//===----------------------------------------------------------------------===//

TEST(BPFCodecRoundTripTest, Programs) {
  CodecContext cc;
  // Linear program with negative offsets and a hi/lo lddw immediate.
  std::vector<uint8_t> linear = concat(
      insnBytes(mkInsn(BPF_ALU64 | BPF_MOV | BPF_K, 1, 0, 0, 42)),
      insnBytes(mkInsn(BPF_ALU64 | BPF_ADD | BPF_X, 3, 1)),
      concat(insnBytes(mkInsn(BPF_LD | BPF_DW | BPF_IMM, 2, 0, 0, -2003195205)),
             insnBytes(mkInsn(0, 0, 0, 0, 0x11223344))),
      insnBytes(mkInsn(BPF_LDX | BPF_W | BPF_MEM, 4, 10, -8)),
      insnBytes(mkInsn(BPF_ST | BPF_W | BPF_MEM, 10, 0, -4, 1)),
      insnBytes(mkInsn(BPF_STX | BPF_DW | BPF_MEM, 10, 3, -16)),
      insnBytes(mkInsn(BPF_JMP | BPF_EXIT)));

  // Branch layout mirroring test/Dialect/BPF/roundtrip.mlir: jcc to a
  // later block, call, ja to the exit.
  std::vector<uint8_t> branch =
      concat(insnBytes(mkInsn(BPF_ALU64 | BPF_MOV | BPF_K, 1, 0, 0, 42)),
             insnBytes(mkInsn(BPF_JMP | BPF_JNE | BPF_K, 1, 0, 2, 0)),
             insnBytes(mkInsn(BPF_JMP | BPF_CALL, 0, 0, 0, 6)),
             insnBytes(mkInsn(BPF_JMP | BPF_JA, 0, 0, 0)),
             insnBytes(mkInsn(BPF_JMP | BPF_EXIT)));

  // Backward jump: the conditional jump skips to a trailing block whose
  // ja returns to the exit block. Jumping back at the entry slot is not
  // representable (the entry block may not have predecessors) and is a
  // classified BadJump, see the failure test.
  std::vector<uint8_t> loop =
      concat(insnBytes(mkInsn(BPF_JMP | BPF_JNE | BPF_K, 1, 0, 1, 0)),
             insnBytes(mkInsn(BPF_JMP | BPF_EXIT)),
             insnBytes(mkInsn(BPF_JMP | BPF_JA, 0, 0, -2)));

  for (const auto &[label, bytes] :
       std::vector<std::pair<const char *, std::vector<uint8_t>>>{
           {"linear", linear}, {"branch", branch}, {"loop", loop}}) {
    bpf::CodecFailure reason;
    auto module = bpf::decodeImage(cc.get(), UnknownLoc::get(cc.get()), bytes,
                                   4, &reason);
    ASSERT_TRUE(succeeded(module))
        << label << ": " << bpf::stringifyCodecError(reason.reason).str()
        << " at slot " << reason.slot;
    EXPECT_TRUE(encodeRoundTrips(*module, bytes)) << label;
    auto again = decode(cc, bytes);
    ASSERT_TRUE(succeeded(again)) << label;
    EXPECT_TRUE(structurallyEqual(*module, *again)) << label;
    (*module)->destroy();
    (*again)->destroy();
  }
}

//===----------------------------------------------------------------------===//
// Table completeness: every .td op encodes to its uapi opcode byte and
// round-trips; a missing table entry fails the encode.
//===----------------------------------------------------------------------===//

TEST(BPFCodecTableTest, Completeness) {
  CodecContext cc;
  // Table integrity: opcodes and names are unique.
  DenseSet<unsigned> opcodes;
  llvm::StringSet<> names;
  for (const bpf::InstSpec &spec : bpf::instTable) {
    EXPECT_TRUE(opcodes.insert(spec.opcode).second) << spec.name;
    EXPECT_TRUE(names.insert(spec.name).second) << spec.name;
  }
  EXPECT_EQ(opcodes.size(), std::size(bpf::instTable));
  EXPECT_EQ(names.size(), std::size(bpf::instTable));

  // Every table entry parses, encodes to its uapi opcode byte, and the
  // bytes decode back.
  for (const bpf::InstSpec &spec : bpf::instTable) {
    std::string line;
    switch (spec.form) {
    case bpf::Form::AluRR:
      line = std::string(spec.name) + " dst = 0, src = 1";
      break;
    case bpf::Form::AluRI:
      line = std::string(spec.name) + " dst = 0, imm = 1";
      break;
    case bpf::Form::AluNeg:
      line = std::string(spec.name) + " dst = 0";
      break;
    case bpf::Form::Mem:
      line = std::string(spec.name) + " dst = 0, src = 1, off = 2";
      break;
    case bpf::Form::St:
      line = std::string(spec.name) + " dst = 0, off = 2, imm = 3";
      break;
    case bpf::Form::Call:
      line = "bpf.call imm = 1";
      break;
    case bpf::Form::Lddw:
      line = "bpf.lddw dst = 0, imm = 1";
      break;
    case bpf::Form::Exit:
      line = "bpf.exit";
      break;
    case bpf::Form::Ja:
      line = "bpf.ja ^bb1";
      break;
    case bpf::Form::JccRR:
      line = std::string(spec.name) + " dst = 0, src = 1, ^bb1, ^bb1";
      break;
    case bpf::Form::JccRI:
      line = std::string(spec.name) + " dst = 0, imm = 1, ^bb1, ^bb1";
      break;
    }
    bool hasTailBlock = spec.form != bpf::Form::Exit;
    bool hasJaLine =
        spec.form != bpf::Form::Exit && spec.form != bpf::Form::Ja &&
        spec.form != bpf::Form::JccRR && spec.form != bpf::Form::JccRI;
    auto parsed = parseOneOp(cc, line, hasTailBlock, hasJaLine);
    ASSERT_TRUE(parsed) << spec.name;
    auto encoded = bpf::encodeImage(bpModule(parsed));
    ASSERT_TRUE(succeeded(encoded)) << spec.name;
    EXPECT_EQ((*encoded)[0], spec.opcode) << spec.name;
    auto back = decode(cc, {encoded->begin(), encoded->end()});
    ASSERT_TRUE(succeeded(back)) << spec.name;
    (*back)->destroy();
  }
}

//===----------------------------------------------------------------------===//
// Random buffers must never crash the decoder; accepted ones round-trip.
//===----------------------------------------------------------------------===//

TEST(BPFCodecFuzzTest, RandomBuffers) {
  CodecContext cc;
  std::mt19937 rng(42);
  std::uniform_int_distribution<size_t> sizeDist(8, 512);
  std::uniform_int_distribution<unsigned> byteDist(0, 255);
  static const uint8_t opcodes[] = {0x95, 0x05, 0x85, 0xb7, 0xbf, 0x07,
                                    0x0f, 0x61, 0x62, 0x63, 0x18};
  size_t accepted = 0;
  ScopedDiagnosticHandler swallow(cc.get(),
                                  [](Diagnostic &) { return success(); });
  for (int i = 0; i < 2000; ++i) {
    std::vector<uint8_t> bytes(sizeDist(rng));
    for (uint8_t &byte : bytes)
      byte = uint8_t(byteDist(rng));
    // Bias the buffers: a valid opcode byte up front, canonical unused
    // fields, and an exit tail on even iterations, so the accepted path
    // is exercised alongside the classified-failure paths.
    bytes[0] = opcodes[rng() % 11];
    bytes[1] = 0;
    if (i % 2 == 0) {
      for (size_t k = 2; k < 8; ++k)
        bytes[k] = 0;
      for (size_t k = bytes.size() - 8; k < bytes.size(); ++k)
        bytes[k] = (k % 8 == 0) ? 0x95 : 0;
    }
    auto module = decode(cc, bytes);
    if (succeeded(module)) {
      ++accepted;
      EXPECT_TRUE(encodeRoundTrips(*module, bytes));
      (*module)->destroy();
    }
  }
  EXPECT_GT(accepted, 0u);
}

//===----------------------------------------------------------------------===//
// Ledger entries: liftImage wraps the decoded module; emitModule wraps a
// clone with the encoded image.
//===----------------------------------------------------------------------===//

TEST(BPFCodecLedgerTest, LiftAndEmit) {
  CodecContext cc;
  std::vector<uint8_t> bytes =
      concat(insnBytes(mkInsn(BPF_ALU64 | BPF_MOV | BPF_K, 1, 0, 0, 42)),
             insnBytes(mkInsn(BPF_JMP | BPF_EXIT)));

  OwningOpRef<ModuleOp> container =
      parseText(cc, "builtin.module { bpf.module @outer cpu = 1 { bpf.func @f "
                    "{ bpf.exit } } }\n");
  ASSERT_TRUE(container);
  OpBuilder builder(container->getBodyRegion());

  auto lift = bpf::liftImage(builder, UnknownLoc::get(cc.get()), bytes, 4);
  ASSERT_TRUE(succeeded(lift));
  EXPECT_EQ(lift->getImage().size(), bytes.size());
  EXPECT_EQ(onlyFunc(cast<bpf::ModuleOp>(lift->getBody().front().front()))
                .getBody()
                .getBlocks()
                .size(),
            1u);

  auto inner = cast<bpf::ModuleOp>(lift->getBody().front().front());
  auto emit = bpf::emitModule(builder, UnknownLoc::get(cc.get()), inner);
  ASSERT_TRUE(succeeded(emit));
  EXPECT_EQ(emit->getImage().size(), bytes.size());
  // The emitted image equals the lifted bytes for an unmutated body.
  StringRef image = emit->getImage();
  EXPECT_EQ(0, std::memcmp(image.data(), bytes.data(), bytes.size()));
}
