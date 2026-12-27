//===- BPFBase.td - BPF dialect base classes ---------------*- tablegen -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef BPF_BASE
#define BPF_BASE

include "mlir/IR/OpBase.td"
include "mlir/IR/SymbolInterfaces.td"
include "mlir/Interfaces/SideEffectInterfaces.td"

//===----------------------------------------------------------------------===//
// Traits.
//===----------------------------------------------------------------------===//

def BPFInstTrait : NativeOpTrait<"BPFInstTrait">;
def BPFFallthroughTrait : NativeOpTrait<"BPFFallthroughTrait">;
def BPFMinCpuV2Trait : NativeOpTrait<"BPFMinCpuV2Trait">;
def BPFMinCpuV3Trait : NativeOpTrait<"BPFMinCpuV3Trait">;

class BPF_CpuTraits<int minCpu> {
  list<Trait> traits = !if(!eq(minCpu, 3), [BPFMinCpuV3Trait],
                           !if(!eq(minCpu, 2), [BPFMinCpuV2Trait], []));
}

//===----------------------------------------------------------------------===//
// Structure: one module per image, one function per module.
//===----------------------------------------------------------------------===//

class BPF_Op<string mnemonic, list<Trait> traits = []> :
        Op<BPF_Dialect, mnemonic, traits>;

def BPF_ModuleOp : BPF_Op<"module",
                          [SymbolTable, SymbolName, SymbolVisibility, Symbol,
                           NoTerminator]> {
  let summary = "one eBPF program image";
  let arguments = (ins SymbolNameAttr:$sym_name,
                       OptionalAttr<StrAttr>:$sym_visibility,
                       I32Attr:$cpu);
  let regions = (region SizedRegion<1>:$body);
  let hasCustomAssemblyFormat = 1;
  let hasVerifier = 1;
}

def BPF_FuncOp : BPF_Op<"func",
                        [SymbolName, SymbolVisibility, Symbol,
                         NoRegionArguments]> {
  let summary = "one function of the image; v0 admits a single function";
  let arguments = (ins SymbolNameAttr:$sym_name,
                       OptionalAttr<StrAttr>:$sym_visibility);
  let regions = (region AnyRegion:$body);
  let hasCustomAssemblyFormat = 1;
  let hasVerifier = 1;
}

//===----------------------------------------------------------------------===//
// Instruction forms.
//===----------------------------------------------------------------------===//

// One instruction form per op; fields are attributes, not operands, since
// there is no SSA form at instruction level. The `opCode` fields are
// documentation; the codec table in BPFEncoding.h is what decodes and
// encodes, and the unit tests pin the two against each other.
class BPF_Inst<string mnemonic, string fmt, int minCpu = 1,
               list<Trait> traits = []> :
        BPF_Op<mnemonic, !listconcat([Pure, BPFInstTrait],
                                     BPF_CpuTraits<minCpu>.traits, traits)> {
  let assemblyFormat = fmt;
}

class BPF_Jcc<string mnemonic, int opcode, int minCpu = 1, string fmt = ""> :
        BPF_Inst<mnemonic, fmt, minCpu, [BPFFallthroughTrait, Terminator]> {
  int opCode = opcode;
  let summary = "eBPF conditional jump";
  let description = [{
    Two successors: the taken target and the fallthrough, which
    BPFFallthroughTrait pins to the lexically next block.
  }];
}

class BPF_Ja<string mnemonic, int opcode, string fmt = ""> :
        BPF_Inst<mnemonic, fmt, /*minCpu=*/1, [Terminator]> {
  int opCode = opcode;
  let summary = "eBPF unconditional jump";
  let description = "One successor; no fields.";
}

class BPF_Exit<string mnemonic, int opcode> :
        BPF_Inst<mnemonic, "attr-dict", /*minCpu=*/1, [Terminator]> {
  int opCode = opcode;
  let summary = "eBPF function exit";
  let description = "No successors; no fields.";
}

class BPF_Call<string mnemonic, int opcode> :
        BPF_Inst<mnemonic, "`imm` `=` $imm attr-dict"> {
  int opCode = opcode;
  let summary = "eBPF helper call";
  let description = [{
    dst and src fields are zero in the encoding and are not carried as
    attributes; the immediate selects the helper.
  }];
  let arguments = (ins I32Attr:$imm);
}

class BPF_AluRR<string mnemonic, int opcode, int minCpu = 1> :
        BPF_Inst<mnemonic, "`dst` `=` $dst `,` `src` `=` $src attr-dict",
                 minCpu> {
  int opCode = opcode;
  let summary = "eBPF arithmetic instruction with a register source";
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
}

class BPF_AluRI<string mnemonic, int opcode, int minCpu = 1> :
        BPF_Inst<mnemonic, "`dst` `=` $dst `,` `imm` `=` $imm attr-dict",
                 minCpu> {
  int opCode = opcode;
  let summary = "eBPF arithmetic instruction with an immediate source";
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
}

class BPF_AluNeg<string mnemonic, int opcode> :
        BPF_Inst<mnemonic, "`dst` `=` $dst attr-dict"> {
  int opCode = opcode;
  let summary = "eBPF register negation";
  let arguments = (ins I8Attr:$dst);
}

// Memory instruction: base register in dst, value register in src, signed
// offset in off.
class BPF_MemOp<string mnemonic, int opcode> :
        BPF_Inst<mnemonic,
                 "`dst` `=` $dst `,` `src` `=` $src `,` `off` `=` $off attr-dict"> {
  int opCode = opcode;
  let summary = "eBPF memory instruction with a register operand";
  let arguments = (ins I8Attr:$dst, I8Attr:$src, I16Attr:$off);
}

class BPF_StInst<string mnemonic, int opcode> :
        BPF_Inst<mnemonic,
                 "`dst` `=` $dst `,` `off` `=` $off `,` `imm` `=` $imm attr-dict"> {
  int opCode = opcode;
  let summary = "eBPF memory store of an immediate";
  let arguments = (ins I8Attr:$dst, I16Attr:$off, I32Attr:$imm);
}

class BPF_Lddw<string mnemonic, int opcode> :
        BPF_Inst<mnemonic, "`dst` `=` $dst `,` `imm` `=` $imm attr-dict"> {
  int opCode = opcode;
  let summary = "eBPF 64-bit immediate load";
  let description = "One op; the codec pairs the two encoding slots.";
  let arguments = (ins I8Attr:$dst, I64Attr:$imm);
}

#endif // BPF_BASE
