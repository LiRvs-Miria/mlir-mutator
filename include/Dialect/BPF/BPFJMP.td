//===- BPFJMP.td - BPF JMP and JMP32 instruction classes ---*- tablegen -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef BPF_JMP
#define BPF_JMP

include "Dialect/BPF/BPFBase.td"

// The JMP32 class gates at cpu v2 and the signed compares at cpu v3;
// jlt/jle stay under-gated on purpose, the oracle rejects what the
// encoding still accepts.

def BPF_Jjeq64RR : BPF_Jcc<"jeq64.rr", 0x1d, 1, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjeq64RI : BPF_Jcc<"jeq64.ri", 0x15, 1, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjeq32RR : BPF_Jcc<"jeq32.rr", 0x1e, 2, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjeq32RI : BPF_Jcc<"jeq32.ri", 0x16, 2, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjgt64RR : BPF_Jcc<"jgt64.rr", 0x2d, 1, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjgt64RI : BPF_Jcc<"jgt64.ri", 0x25, 1, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjgt32RR : BPF_Jcc<"jgt32.rr", 0x2e, 2, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjgt32RI : BPF_Jcc<"jgt32.ri", 0x26, 2, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjge64RR : BPF_Jcc<"jge64.rr", 0x3d, 1, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjge64RI : BPF_Jcc<"jge64.ri", 0x35, 1, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjge32RR : BPF_Jcc<"jge32.rr", 0x3e, 2, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjge32RI : BPF_Jcc<"jge32.ri", 0x36, 2, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjset64RR : BPF_Jcc<"jset64.rr", 0x4d, 1, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjset64RI : BPF_Jcc<"jset64.ri", 0x45, 1, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjset32RR : BPF_Jcc<"jset32.rr", 0x4e, 2, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjset32RI : BPF_Jcc<"jset32.ri", 0x46, 2, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjne64RR : BPF_Jcc<"jne64.rr", 0x5d, 1, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjne64RI : BPF_Jcc<"jne64.ri", 0x55, 1, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjne32RR : BPF_Jcc<"jne32.rr", 0x5e, 2, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjne32RI : BPF_Jcc<"jne32.ri", 0x56, 2, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjsgt64RR : BPF_Jcc<"jsgt64.rr", 0x6d, 3, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjsgt64RI : BPF_Jcc<"jsgt64.ri", 0x65, 3, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjsgt32RR : BPF_Jcc<"jsgt32.rr", 0x6e, 3, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjsgt32RI : BPF_Jcc<"jsgt32.ri", 0x66, 3, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjsge64RR : BPF_Jcc<"jsge64.rr", 0x7d, 3, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjsge64RI : BPF_Jcc<"jsge64.ri", 0x75, 3, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjsge32RR : BPF_Jcc<"jsge32.rr", 0x7e, 3, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjsge32RI : BPF_Jcc<"jsge32.ri", 0x76, 3, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjlt64RR : BPF_Jcc<"jlt64.rr", 0xad, 1, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjlt64RI : BPF_Jcc<"jlt64.ri", 0xa5, 1, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjlt32RR : BPF_Jcc<"jlt32.rr", 0xae, 2, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjlt32RI : BPF_Jcc<"jlt32.ri", 0xa6, 2, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjle64RR : BPF_Jcc<"jle64.rr", 0xbd, 1, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjle64RI : BPF_Jcc<"jle64.ri", 0xb5, 1, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjle32RR : BPF_Jcc<"jle32.rr", 0xbe, 2, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjle32RI : BPF_Jcc<"jle32.ri", 0xb6, 2, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjslt64RR : BPF_Jcc<"jslt64.rr", 0xcd, 3, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjslt64RI : BPF_Jcc<"jslt64.ri", 0xc5, 3, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjslt32RR : BPF_Jcc<"jslt32.rr", 0xce, 3, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjslt32RI : BPF_Jcc<"jslt32.ri", 0xc6, 3, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjsle64RR : BPF_Jcc<"jsle64.rr", 0xdd, 3, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjsle64RI : BPF_Jcc<"jsle64.ri", 0xd5, 3, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjsle32RR : BPF_Jcc<"jsle32.rr", 0xde, 3, "`dst` `=` $dst `,` `src` `=` $src `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I8Attr:$src);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Jjsle32RI : BPF_Jcc<"jsle32.ri", 0xd6, 3, "`dst` `=` $dst `,` `imm` `=` $imm `,` $taken `,` $fallthrough attr-dict"> {
  let arguments = (ins I8Attr:$dst, I32Attr:$imm);
  let successors = (successor AnySuccessor:$taken, AnySuccessor:$fallthrough);
}

def BPF_Ja : BPF_Ja<"ja", 0x05, "$target attr-dict"> {
  let successors = (successor AnySuccessor:$target);
}
def BPF_Call : BPF_Call<"call", 0x85>;
def BPF_Exit : BPF_Exit<"exit", 0x95>;

#endif // BPF_JMP
