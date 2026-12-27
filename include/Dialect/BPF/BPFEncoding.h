//===- BPFEncoding.h - BPF instruction encoding table ------ ----*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The codec's single source of truth for the instruction encoding, in the
// style of mlir/Target/Wasm/WasmBinaryEncoding.h. The `int opCode` fields
// in the .td files are documentation; this table is what decodes and
// encodes, and the unit tests pin the two against each other.
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_BPFENCODING_H
#define MUTATOR_BPFENCODING_H

#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/StringRef.h"

#include <array>
#include <cstdint>

namespace mlir::mutator::bpf {

/// One row per instruction form; derived from the .td defs, which follow
/// the uapi opcode tables in linux/bpf{,_common}.h.
enum class Form {
  Ja,
  Exit,
  Call,
  AluRR,
  AluRI,
  AluNeg,
  Mem,
  St,
  Lddw,
  JccRR,
  JccRI,
};

struct InstSpec {
  uint8_t opcode;
  const char *name;
  Form form;
};

inline constexpr InstSpec instTable[] = {
    // ALU64: BPF_ALU64 | op | BPF_K / BPF_X.
    {0x07, "bpf.add64.ri", Form::AluRI},
    {0x0f, "bpf.add64.rr", Form::AluRR},
    {0x17, "bpf.sub64.ri", Form::AluRI},
    {0x1f, "bpf.sub64.rr", Form::AluRR},
    {0x27, "bpf.mul64.ri", Form::AluRI},
    {0x2f, "bpf.mul64.rr", Form::AluRR},
    {0x37, "bpf.div64.ri", Form::AluRI},
    {0x3f, "bpf.div64.rr", Form::AluRR},
    {0x47, "bpf.or64.ri", Form::AluRI},
    {0x4f, "bpf.or64.rr", Form::AluRR},
    {0x57, "bpf.and64.ri", Form::AluRI},
    {0x5f, "bpf.and64.rr", Form::AluRR},
    {0x67, "bpf.lsh64.ri", Form::AluRI},
    {0x6f, "bpf.lsh64.rr", Form::AluRR},
    {0x77, "bpf.rsh64.ri", Form::AluRI},
    {0x7f, "bpf.rsh64.rr", Form::AluRR},
    {0x87, "bpf.neg64.r", Form::AluNeg},
    {0x97, "bpf.mod64.ri", Form::AluRI},
    {0x9f, "bpf.mod64.rr", Form::AluRR},
    {0xa7, "bpf.xor64.ri", Form::AluRI},
    {0xaf, "bpf.xor64.rr", Form::AluRR},
    {0xb7, "bpf.mov64.ri", Form::AluRI},
    {0xbf, "bpf.mov64.rr", Form::AluRR},
    {0xc7, "bpf.arsh64.ri", Form::AluRI},
    {0xcf, "bpf.arsh64.rr", Form::AluRR},
    // ALU32: BPF_ALU | op | BPF_K / BPF_X.
    {0x04, "bpf.add32.ri", Form::AluRI},
    {0x0c, "bpf.add32.rr", Form::AluRR},
    {0x14, "bpf.sub32.ri", Form::AluRI},
    {0x1c, "bpf.sub32.rr", Form::AluRR},
    {0x24, "bpf.mul32.ri", Form::AluRI},
    {0x2c, "bpf.mul32.rr", Form::AluRR},
    {0x34, "bpf.div32.ri", Form::AluRI},
    {0x3c, "bpf.div32.rr", Form::AluRR},
    {0x44, "bpf.or32.ri", Form::AluRI},
    {0x4c, "bpf.or32.rr", Form::AluRR},
    {0x54, "bpf.and32.ri", Form::AluRI},
    {0x5c, "bpf.and32.rr", Form::AluRR},
    {0x64, "bpf.lsh32.ri", Form::AluRI},
    {0x6c, "bpf.lsh32.rr", Form::AluRR},
    {0x74, "bpf.rsh32.ri", Form::AluRI},
    {0x7c, "bpf.rsh32.rr", Form::AluRR},
    {0x84, "bpf.neg32.r", Form::AluNeg},
    {0x94, "bpf.mod32.ri", Form::AluRI},
    {0x9c, "bpf.mod32.rr", Form::AluRR},
    {0xa4, "bpf.xor32.ri", Form::AluRI},
    {0xac, "bpf.xor32.rr", Form::AluRR},
    {0xb4, "bpf.mov32.ri", Form::AluRI},
    {0xbc, "bpf.mov32.rr", Form::AluRR},
    {0xc4, "bpf.arsh32.ri", Form::AluRI},
    {0xcc, "bpf.arsh32.rr", Form::AluRR},
    // JMP.
    {0x05, "bpf.ja", Form::Ja},
    {0x15, "bpf.jeq64.ri", Form::JccRI},
    {0x1d, "bpf.jeq64.rr", Form::JccRR},
    {0x25, "bpf.jgt64.ri", Form::JccRI},
    {0x2d, "bpf.jgt64.rr", Form::JccRR},
    {0x35, "bpf.jge64.ri", Form::JccRI},
    {0x3d, "bpf.jge64.rr", Form::JccRR},
    {0x45, "bpf.jset64.ri", Form::JccRI},
    {0x4d, "bpf.jset64.rr", Form::JccRR},
    {0x55, "bpf.jne64.ri", Form::JccRI},
    {0x5d, "bpf.jne64.rr", Form::JccRR},
    {0x65, "bpf.jsgt64.ri", Form::JccRI},
    {0x6d, "bpf.jsgt64.rr", Form::JccRR},
    {0x75, "bpf.jsge64.ri", Form::JccRI},
    {0x7d, "bpf.jsge64.rr", Form::JccRR},
    {0xa5, "bpf.jlt64.ri", Form::JccRI},
    {0xad, "bpf.jlt64.rr", Form::JccRR},
    {0xb5, "bpf.jle64.ri", Form::JccRI},
    {0xbd, "bpf.jle64.rr", Form::JccRR},
    {0xc5, "bpf.jslt64.ri", Form::JccRI},
    {0xcd, "bpf.jslt64.rr", Form::JccRR},
    {0xd5, "bpf.jsle64.ri", Form::JccRI},
    {0xdd, "bpf.jsle64.rr", Form::JccRR},
    // JMP32.
    {0x16, "bpf.jeq32.ri", Form::JccRI},
    {0x1e, "bpf.jeq32.rr", Form::JccRR},
    {0x26, "bpf.jgt32.ri", Form::JccRI},
    {0x2e, "bpf.jgt32.rr", Form::JccRR},
    {0x36, "bpf.jge32.ri", Form::JccRI},
    {0x3e, "bpf.jge32.rr", Form::JccRR},
    {0x46, "bpf.jset32.ri", Form::JccRI},
    {0x4e, "bpf.jset32.rr", Form::JccRR},
    {0x56, "bpf.jne32.ri", Form::JccRI},
    {0x5e, "bpf.jne32.rr", Form::JccRR},
    {0x66, "bpf.jsgt32.ri", Form::JccRI},
    {0x6e, "bpf.jsgt32.rr", Form::JccRR},
    {0x76, "bpf.jsge32.ri", Form::JccRI},
    {0x7e, "bpf.jsge32.rr", Form::JccRR},
    {0xa6, "bpf.jlt32.ri", Form::JccRI},
    {0xae, "bpf.jlt32.rr", Form::JccRR},
    {0xb6, "bpf.jle32.ri", Form::JccRI},
    {0xbe, "bpf.jle32.rr", Form::JccRR},
    {0xc6, "bpf.jslt32.ri", Form::JccRI},
    {0xce, "bpf.jslt32.rr", Form::JccRR},
    {0xd6, "bpf.jsle32.ri", Form::JccRI},
    {0xde, "bpf.jsle32.rr", Form::JccRR},
    {0x85, "bpf.call", Form::Call},
    {0x95, "bpf.exit", Form::Exit},
    // Memory: BPF_LDX / BPF_ST / BPF_STX | size | BPF_MEM; lddw.
    {0x61, "bpf.ldxw.rr", Form::Mem},
    {0x69, "bpf.ldxh.rr", Form::Mem},
    {0x71, "bpf.ldxb.rr", Form::Mem},
    {0x79, "bpf.ldxdw.rr", Form::Mem},
    {0x62, "bpf.stw.ri", Form::St},
    {0x6a, "bpf.sth.ri", Form::St},
    {0x72, "bpf.stb.ri", Form::St},
    {0x7a, "bpf.stdw.ri", Form::St},
    {0x63, "bpf.stxw.rr", Form::Mem},
    {0x6b, "bpf.stxh.rr", Form::Mem},
    {0x73, "bpf.stxb.rr", Form::Mem},
    {0x7b, "bpf.stxdw.rr", Form::Mem},
    {0x18, "bpf.lddw", Form::Lddw},
};

/// Lookup indexes over instTable, built once: encode runs per mutation
/// attempt, so the per-op name lookup must not scan the table.
struct InstTableIndex {
  std::array<const InstSpec *, 256> byOpcode = {};
  llvm::StringMap<const InstSpec *> byName;

  InstTableIndex() {
    for (const InstSpec &spec : instTable) {
      byOpcode[spec.opcode] = &spec;
      byName[spec.name] = &spec;
    }
  }
};

/// The instruction form for an opcode byte, or null when the byte is not
/// in the v0 op table.
inline const InstSpec *findByOpcode(uint8_t opcode) {
  static const InstTableIndex index;
  return index.byOpcode[opcode];
}

/// The instruction form for an operation name, or null when the name is
/// not in the v0 op table.
inline const InstSpec *findByName(StringRef name) {
  static const InstTableIndex index;
  auto it = index.byName.find(name);
  return it == index.byName.end() ? nullptr : it->second;
}

} // namespace mlir::mutator::bpf

#endif // MUTATOR_BPFENCODING_H
