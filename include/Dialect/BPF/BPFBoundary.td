//===- BPFBoundary.td - BPF ledger boundary ops ------------*- tablegen -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef BPF_BOUNDARY
#define BPF_BOUNDARY

include "Dialect/BPF/BPFBase.td"

multiclass BPF_Ledger<string mnemonic> {
  def OP : BPF_Op<mnemonic, [SymbolTable, NoTerminator]> {
    let summary = mnemonic # " ledger op recording one boundary image";
    let description = [{
      Carries the raw image bytes the module was lifted from or encodes to.
      The image is a raw string attribute; any byte sequence round-trips
      through the escaped string form.
    }];
    let arguments = (ins StrAttr:$image);
    let regions = (region SizedRegion<1>:$body);
    let hasCustomAssemblyFormat = 1;
    let hasVerifier = 1;
  }
}

defm Lift : BPF_Ledger<"lift">;
defm Emit : BPF_Ledger<"emit">;

#endif // BPF_BOUNDARY
