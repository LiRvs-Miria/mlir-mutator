//===- BPFMem.td - BPF LDX, ST, STX and LDDW classes -------*- tablegen -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef BPF_MEM
#define BPF_MEM

include "Dialect/BPF/BPFBase.td"

// BPF_MEM mode, per access size.

def BPF_LdxW  : BPF_MemOp<"ldxw.rr",  0x61>;
def BPF_LdxH  : BPF_MemOp<"ldxh.rr",  0x69>;
def BPF_LdxB  : BPF_MemOp<"ldxb.rr",  0x71>;
def BPF_LdxDw : BPF_MemOp<"ldxdw.rr", 0x79>;

def BPF_StW  : BPF_StInst<"stw.ri",  0x62>;
def BPF_StH  : BPF_StInst<"sth.ri",  0x6a>;
def BPF_StB  : BPF_StInst<"stb.ri",  0x72>;
def BPF_StDw : BPF_StInst<"stdw.ri", 0x7a>;

def BPF_StxW  : BPF_MemOp<"stxw.rr",  0x63>;
def BPF_StxH  : BPF_MemOp<"stxh.rr",  0x6b>;
def BPF_StxB  : BPF_MemOp<"stxb.rr",  0x73>;
def BPF_StxDw : BPF_MemOp<"stxdw.rr", 0x7b>;

def BPF_LddwInst : BPF_Lddw<"lddw", 0x18>;

#endif // BPF_MEM
