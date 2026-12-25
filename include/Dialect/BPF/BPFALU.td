//===- BPFALU.td - BPF ALU64 and ALU32 instruction classes -*- tablegen -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef BPF_ALU
#define BPF_ALU

include "Dialect/BPF/BPFBase.td"

// One row per BPF_OP nibble; the opcode byte is class | nibble | src.

multiclass BPF_Alu64<string mnem, int nibble, int minCpu = 1> {
  def RR : BPF_AluRR<mnem # ".rr", !or(!or(0x07, nibble), 0x08), minCpu>;
  def RI : BPF_AluRI<mnem # ".ri", !or(0x07, nibble), minCpu>;
}

multiclass BPF_Alu32<string mnem, int nibble, int minCpu = 1> {
  def RR : BPF_AluRR<mnem # ".rr", !or(!or(0x04, nibble), 0x08), minCpu>;
  def RI : BPF_AluRI<mnem # ".ri", !or(0x04, nibble), minCpu>;
}

multiclass BPF_Alu<string mnem, int nibble> {
  defm ALU64 : BPF_Alu64<mnem # "64", nibble>;
  defm ALU32 : BPF_Alu32<mnem # "32", nibble>;
}

defm Add  : BPF_Alu<"add",  0x00>;
defm Sub  : BPF_Alu<"sub",  0x10>;
defm Mul  : BPF_Alu<"mul",  0x20>;
defm Div  : BPF_Alu<"div",  0x30>;
defm Or   : BPF_Alu<"or",   0x40>;
defm And  : BPF_Alu<"and",  0x50>;
defm Lsh  : BPF_Alu<"lsh",  0x60>;
defm Rsh  : BPF_Alu<"rsh",  0x70>;
defm Mod  : BPF_Alu<"mod",  0x90>;
defm Xor  : BPF_Alu<"xor",  0xa0>;
defm Mov  : BPF_Alu<"mov",  0xb0>;
defm Arsh : BPF_Alu<"arsh", 0xc0>;

def BPF_Neg64R : BPF_AluNeg<"neg64.r", 0x87>;
def BPF_Neg32R : BPF_AluNeg<"neg32.r", 0x84>;

#endif // BPF_ALU
