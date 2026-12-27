//===- BPFCodec.cpp - eBPF image codec ------------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/BPF/BPFCodec.h"

#include "Dialect/BPF/BPFEncoding.h"

#include "mlir/IR/BuiltinAttributes.h"
#include "mlir/IR/BuiltinTypes.h"
#include "mlir/IR/Diagnostics.h"
#include "mlir/IR/Verifier.h"

#include "llvm/ADT/DenseMap.h"
#include "llvm/Support/Endian.h"

using namespace mlir;

namespace mlir::mutator::bpf {
namespace {

bool isTerminator(Form form) {
  return form == Form::Ja || form == Form::Exit || form == Form::JccRR ||
         form == Form::JccRI;
}

//===----------------------------------------------------------------------===//
// Byte access.
//===----------------------------------------------------------------------===//
// The field layout follows struct bpf_insn from the kernel uapi
// (include/uapi/linux/bpf.h, RFC 9669): one opcode byte, a dst/src nibble
// byte, a signed 16-bit offset and a signed 32-bit immediate, all
// little-endian. Manual shifts, as in the BPF MC disassembler.

uint8_t rd8(const uint8_t *insn) { return insn[1]; }

uint16_t rd16(const uint8_t *insn) {
  return llvm::support::endian::read<uint16_t>(insn + 2,
                                               llvm::endianness::little);
}

uint32_t rd32(const uint8_t *insn) {
  return llvm::support::endian::read<uint32_t>(insn + 4,
                                               llvm::endianness::little);
}

void wr8(uint8_t *insn, uint8_t value) { insn[1] = value; }

void wr16(uint8_t *insn, uint16_t value) {
  llvm::support::endian::write<uint16_t>(insn + 2, value,
                                         llvm::endianness::little);
}

void wr32(uint8_t *insn, uint32_t value) {
  llvm::support::endian::write<uint32_t>(insn + 4, value,
                                         llvm::endianness::little);
}

//===----------------------------------------------------------------------===//
// Decode.
//===----------------------------------------------------------------------===//

struct DecodedInst {
  const InstSpec *spec;
  size_t pc;     // slot index of the instruction
  size_t nextPc; // slot index of the next instruction (lddw: pc + 2)
  uint8_t dst;
  uint8_t src;
  int16_t off;
  int32_t imm;
  uint32_t immHi; // lddw continuation immediate
};

FailureOr<ModuleOp> decodeImageImpl(MLIRContext *context, Location location,
                                    ArrayRef<uint8_t> bytes, unsigned cpu,
                                    CodecFailure *failureOut) {
  auto fail = [&](CodecError reason, size_t slot) -> FailureOr<ModuleOp> {
    if (failureOut) {
      failureOut->reason = reason;
      failureOut->slot = slot;
    }
    emitError(location, "cannot decode BPF image: ")
        .append(stringifyCodecError(reason), " at slot ", slot)
        .report();
    return failure();
  };

  if (cpu < 1 || cpu > 4)
    return fail(CodecError::Verify, 0);
  if (bytes.empty() || bytes.size() % 8 != 0)
    return fail(CodecError::BadLength, 0);
  size_t nSlots = bytes.size() / 8;
  auto slot = [&](size_t pc) -> const uint8_t * {
    return bytes.data() + pc * 8;
  };

  // Pass 1: classify each instruction and enforce canonical encodings.
  // Accepted images are the canonical encodings; exact byte round-trip is
  // only owed for them (docs/design/dialects/bpf.md 2, 7).
  SmallVector<DecodedInst> insts;
  SmallVector<ssize_t, 0> slotToInst(nSlots, -1);
  size_t pc = 0;
  while (pc < nSlots) {
    const uint8_t *insn = slot(pc);
    const InstSpec *spec = findByOpcode(insn[0]);
    if (!spec)
      return fail(CodecError::UnsupportedOpcode, pc);
    DecodedInst d;
    d.spec = spec;
    d.pc = pc;
    d.nextPc = pc + 1;
    d.dst = rd8(insn) & 0xf;
    d.src = rd8(insn) >> 4;
    d.off = static_cast<int16_t>(rd16(insn));
    d.imm = static_cast<int32_t>(rd32(insn));
    d.immHi = 0;
    bool canonical = true;
    switch (spec->form) {
    case Form::Exit:
      canonical = !rd8(insn) && !d.off && !d.imm;
      break;
    case Form::Call:
      canonical = !rd8(insn) && !d.off;
      break;
    case Form::Ja:
      canonical = !d.imm;
      break;
    case Form::AluRR:
      canonical = !d.off && !d.imm;
      break;
    case Form::JccRR:
      canonical = !d.imm; // off is the taken-target offset
      break;
    case Form::AluRI:
      canonical = !d.src && !d.off;
      break;
    case Form::JccRI:
      canonical = !d.src; // off is the taken-target offset
      break;
    case Form::AluNeg:
      canonical = !d.src && !d.off && !d.imm;
      break;
    case Form::Mem:
      canonical = !d.imm;
      break;
    case Form::St:
      canonical = !d.src;
      break;
    case Form::Lddw: {
      if (pc + 1 >= nSlots)
        return fail(CodecError::BadLength, pc);
      canonical = !d.src && !d.off;
      const uint8_t *cont = slot(pc + 1);
      if (cont[0] || cont[1] || cont[2] || cont[3])
        return fail(CodecError::NonCanonical, pc + 1);
      d.immHi = rd32(cont);
      d.nextPc = pc + 2;
      break;
    }
    }
    if (!canonical)
      return fail(CodecError::NonCanonical, pc);
    slotToInst[pc] = ssize_t(insts.size());
    insts.push_back(d);
    pc = d.nextPc;
  }

  // Pass 2: resolve jump targets and place the block starts. A conditional
  // jump has two successors, branch target and fallthrough; the fallthrough
  // block is the next block in layout (docs/design/dialects/bpf.md 3).
  SmallVector<bool, 0> isStart(nSlots, false);
  auto setStart = [&](size_t pc) {
    if (pc < nSlots)
      isStart[pc] = true;
  };
  setStart(insts.front().pc);
  for (const DecodedInst &d : insts) {
    if (d.spec->form == Form::Ja || d.spec->form == Form::JccRR ||
        d.spec->form == Form::JccRI) {
      if (d.spec->form != Form::Ja && d.nextPc >= nSlots)
        return fail(CodecError::BadJump, d.pc); // fallthrough outside the image
      int64_t target = int64_t(d.pc) + 1 + d.off;
      if (target < 0 || target >= int64_t(nSlots) ||
          slotToInst[size_t(target)] < 0)
        return fail(CodecError::BadJump, d.pc);
      if (target == 0) // the entry block may not have predecessors
        return fail(CodecError::BadJump, d.pc);
      setStart(size_t(target));
    }
    if (isTerminator(d.spec->form))
      setStart(d.nextPc);
  }

  SmallVector<size_t> starts;
  for (size_t pc = 0; pc < nSlots; ++pc)
    if (isStart[pc])
      starts.push_back(pc);

  // Every block must end in a terminator; a block that falls off the end
  // of the image has none.
  for (size_t k = 0; k < starts.size(); ++k) {
    size_t blockEnd = k + 1 < starts.size() ? starts[k + 1] : nSlots;
    size_t lastPc = starts[k];
    for (size_t pc = starts[k]; pc < blockEnd;
         pc = insts[size_t(slotToInst[pc])].nextPc)
      lastPc = pc;
    const DecodedInst &last = insts[size_t(slotToInst[lastPc])];
    if (!isTerminator(last.spec->form))
      return fail(CodecError::MissingTerminator, lastPc);
  }

  // Build the module detached: bpf.module { bpf.func { blocks } }.
  OperationState modState(UnknownLoc::get(context),
                          ModuleOp::getOperationName());
  modState.addAttribute("sym_name", StringAttr::get(context, "prog"));
  modState.addAttribute(
      "cpu", IntegerAttr::get(IntegerType::get(context, 32), APInt(32, cpu)));
  modState.addRegion();
  ModuleOp module = cast<ModuleOp>(Operation::create(modState));
  Block *modBlock = new Block;
  module->getRegion(0).push_back(modBlock);

  OperationState funcState(UnknownLoc::get(context),
                           FuncOp::getOperationName());
  funcState.addAttribute("sym_name", StringAttr::get(context, "main"));
  funcState.addRegion();
  FuncOp func = cast<FuncOp>(Operation::create(funcState));
  modBlock->push_back(func);

  DenseMap<size_t, Block *> blockAt;
  for (size_t start : starts) {
    Block *block = new Block;
    func->getRegion(0).push_back(block);
    blockAt[start] = block;
  }

  Builder builder(context);
  for (size_t k = 0; k < starts.size(); ++k) {
    size_t blockStart = starts[k];
    size_t blockEnd = k + 1 < starts.size() ? starts[k + 1] : nSlots;
    Block *block = blockAt[blockStart];
    OpBuilder b(block, block->end());
    for (size_t pc = blockStart; pc < blockEnd;) {
      const DecodedInst &d = insts[size_t(slotToInst[pc])];
      OperationState st(UnknownLoc::get(context), d.spec->name);
      switch (d.spec->form) {
      case Form::AluRR:
      case Form::JccRR:
        st.addAttribute("dst", builder.getI8IntegerAttr(d.dst));
        st.addAttribute("src", builder.getI8IntegerAttr(d.src));
        break;
      case Form::AluRI:
      case Form::JccRI:
        st.addAttribute("dst", builder.getI8IntegerAttr(d.dst));
        st.addAttribute("imm", builder.getI32IntegerAttr(d.imm));
        break;
      case Form::AluNeg:
        st.addAttribute("dst", builder.getI8IntegerAttr(d.dst));
        break;
      case Form::Mem:
        st.addAttribute("dst", builder.getI8IntegerAttr(d.dst));
        st.addAttribute("src", builder.getI8IntegerAttr(d.src));
        st.addAttribute("off", builder.getI16IntegerAttr(d.off));
        break;
      case Form::St:
        st.addAttribute("dst", builder.getI8IntegerAttr(d.dst));
        st.addAttribute("off", builder.getI16IntegerAttr(d.off));
        st.addAttribute("imm", builder.getI32IntegerAttr(d.imm));
        break;
      case Form::Call:
        st.addAttribute("imm", builder.getI32IntegerAttr(d.imm));
        break;
      case Form::Lddw:
        st.addAttribute("dst", builder.getI8IntegerAttr(d.dst));
        st.addAttribute(
            "imm", IntegerAttr::get(IntegerType::get(context, 64),
                                    APInt(64, (uint64_t(uint32_t(d.imm)) |
                                               (uint64_t(d.immHi) << 32)))));
        break;
      case Form::Ja:
      case Form::Exit:
        break;
      }
      if (d.spec->form == Form::JccRR || d.spec->form == Form::JccRI) {
        st.addSuccessors(
            {blockAt[size_t(int64_t(d.pc) + 1 + d.off)], blockAt[d.nextPc]});
      } else if (d.spec->form == Form::Ja) {
        st.addSuccessors(blockAt[size_t(int64_t(d.pc) + 1 + d.off)]);
      }
      b.create(st);
      pc = d.nextPc;
    }
  }

  if (failed(verify(module.getOperation()))) {
    module->destroy();
    return fail(CodecError::Verify, 0);
  }
  return module;
}

} // namespace

FailureOr<ModuleOp> decodeImage(MLIRContext *context, Location location,
                                ArrayRef<uint8_t> bytes, unsigned cpu,
                                CodecFailure *failure) {
  return decodeImageImpl(context, location, bytes, cpu, failure);
}

StringRef stringifyCodecError(CodecError error) {
  switch (error) {
  case CodecError::BadLength:
    return "bad-length";
  case CodecError::UnsupportedOpcode:
    return "unsupported-opcode";
  case CodecError::NonCanonical:
    return "non-canonical";
  case CodecError::BadJump:
    return "bad-jump";
  case CodecError::MissingTerminator:
    return "missing-terminator";
  case CodecError::OffsetRange:
    return "offset-range";
  case CodecError::Verify:
    return "verify";
  }
  return "unknown";
}

//===----------------------------------------------------------------------===//
// Encode.
//===----------------------------------------------------------------------===//

FailureOr<SmallVector<uint8_t, 0>> encodeImage(ModuleOp module) {
  // The module must hold exactly one function; encodeImage runs on verified
  // modules (the emit verifier walks verified children).
  FuncOp func;
  for (Operation &op : module.getBody().getOps())
    if (auto f = dyn_cast<FuncOp>(op)) {
      if (func)
        return failure();
      func = f;
    }
  if (!func)
    return failure();

  // Slot pcs: an lddw is one op occupying two encoding slots.
  DenseMap<Block *, int64_t> startPc;
  int64_t pc = 0;
  for (Block &block : func.getBody()) {
    startPc[&block] = pc;
    for (Operation &op : block) {
      const InstSpec *spec = findByName(op.getName().getStringRef());
      if (!spec)
        return failure();
      pc += spec->form == Form::Lddw ? 2 : 1;
    }
  }

  auto readI8 = [&](Operation *op, StringRef name) -> FailureOr<uint8_t> {
    auto attr = op->getAttrOfType<IntegerAttr>(name);
    if (!attr)
      return failure();
    return uint8_t(attr.getValue().getZExtValue());
  };
  auto readI16 = [&](Operation *op, StringRef name) -> FailureOr<int16_t> {
    auto attr = op->getAttrOfType<IntegerAttr>(name);
    if (!attr)
      return failure();
    return int16_t(attr.getValue().getSExtValue());
  };
  auto readI32 = [&](Operation *op, StringRef name) -> FailureOr<int32_t> {
    auto attr = op->getAttrOfType<IntegerAttr>(name);
    if (!attr)
      return failure();
    return int32_t(attr.getValue().getSExtValue());
  };

  SmallVector<uint8_t, 0> out;
  pc = 0;
  for (Block &block : func.getBody()) {
    for (Operation &op : block) {
      const InstSpec *spec = findByName(op.getName().getStringRef());
      if (!spec)
        return failure();
      uint8_t insn[16] = {};
      insn[0] = spec->opcode;
      uint8_t *body = insn;
      uint8_t *cont = insn + 8;
      switch (spec->form) {
      case Form::AluRR:
      case Form::JccRR: {
        auto dst = readI8(&op, "dst");
        auto src = readI8(&op, "src");
        if (failed(dst) || failed(src))
          return failure();
        wr8(body, (*src << 4) | *dst);
        break;
      }
      case Form::AluRI:
      case Form::JccRI: {
        auto dst = readI8(&op, "dst");
        auto imm = readI32(&op, "imm");
        if (failed(dst) || failed(imm))
          return failure();
        wr8(body, *dst);
        wr32(body, uint32_t(*imm));
        break;
      }
      case Form::AluNeg: {
        auto dst = readI8(&op, "dst");
        if (failed(dst))
          return failure();
        wr8(body, *dst);
        break;
      }
      case Form::Mem: {
        auto dst = readI8(&op, "dst");
        auto src = readI8(&op, "src");
        auto off = readI16(&op, "off");
        if (failed(dst) || failed(src) || failed(off))
          return failure();
        wr8(body, (*src << 4) | *dst);
        wr16(body, uint16_t(*off));
        break;
      }
      case Form::St: {
        auto dst = readI8(&op, "dst");
        auto off = readI16(&op, "off");
        auto imm = readI32(&op, "imm");
        if (failed(dst) || failed(off) || failed(imm))
          return failure();
        wr8(body, *dst);
        wr16(body, uint16_t(*off));
        wr32(body, uint32_t(*imm));
        break;
      }
      case Form::Call: {
        auto imm = readI32(&op, "imm");
        if (failed(imm))
          return failure();
        wr32(body, uint32_t(*imm));
        break;
      }
      case Form::Lddw: {
        auto attr = op.getAttrOfType<IntegerAttr>("imm");
        auto dst = readI8(&op, "dst");
        if (!attr || failed(dst))
          return failure();
        uint64_t value = attr.getValue().getZExtValue();
        wr8(body, *dst);
        wr32(body, uint32_t(value));
        wr32(cont, uint32_t(value >> 32));
        break;
      }
      case Form::Ja:
      case Form::Exit:
        break;
      }
      if (spec->form == Form::Ja || spec->form == Form::JccRR ||
          spec->form == Form::JccRI) {
        // Recompute the offset relative to the next slot so edits that
        // insert or delete instructions keep the targets (bpf.md 3).
        Block *target = op.getSuccessor(0);
        auto it = startPc.find(target);
        if (it == startPc.end())
          return failure();
        int64_t off = it->second - (pc + 1);
        if (off < -32768 || off > 32767)
          return failure();
        wr16(body, uint16_t(int16_t(off)));
      }
      size_t slots = spec->form == Form::Lddw ? 2 : 1;
      out.append(insn, insn + slots * 8);
      pc += slots;
    }
  }
  return out;
}

//===----------------------------------------------------------------------===//
// Ledger entries.
//===----------------------------------------------------------------------===//

FailureOr<LiftOp> liftImage(OpBuilder &builder, Location location,
                            ArrayRef<uint8_t> bytes, unsigned cpu,
                            CodecFailure *failureOut) {
  auto module =
      decodeImageImpl(builder.getContext(), location, bytes, cpu, failureOut);
  if (failed(module))
    return failure();
  OperationState state(UnknownLoc::get(builder.getContext()),
                       LiftOp::getOperationName());
  state.addAttribute(
      "image",
      StringAttr::get(builder.getContext(),
                      StringRef(reinterpret_cast<const char *>(bytes.data()),
                                bytes.size())));
  Region *body = state.addRegion();
  body->push_back(new Block);
  auto lift = cast<LiftOp>(builder.create(state));
  lift.getBody().front().push_back(*module);
  return lift;
}

FailureOr<EmitOp> emitModule(OpBuilder &builder, Location location,
                             ModuleOp module) {
  auto image = encodeImage(module);
  if (failed(image)) {
    emitError(location, "cannot encode the module body").report();
    return failure();
  }
  OperationState state(UnknownLoc::get(builder.getContext()),
                       EmitOp::getOperationName());
  state.addAttribute(
      "image",
      StringAttr::get(builder.getContext(),
                      StringRef(reinterpret_cast<const char *>(image->data()),
                                image->size())));
  Region *body = state.addRegion();
  body->push_back(new Block);
  auto emit = cast<EmitOp>(builder.create(state));
  OpBuilder inner(emit.getBody());
  inner.clone(*module);
  return emit;
}

} // namespace mlir::mutator::bpf
