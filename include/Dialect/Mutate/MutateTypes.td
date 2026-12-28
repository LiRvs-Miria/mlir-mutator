//===- MutateTypes.td - Mutate dialect types -------------------*- tablegen -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef MUTATE_TYPES
#define MUTATE_TYPES

include "mlir/IR/AttrTypeBase.td"
include "Dialect/Mutate/MutateDialect.td"

//===----------------------------------------------------------------------===//
// Mutate type definitions
//===----------------------------------------------------------------------===//

class Mutate_Type<string name, string typeMnemonic, list<Trait> traits = []>
    : TypeDef<Mutate_Dialect, name, traits> {
  let mnemonic = typeMnemonic;
}

def Mutate_EntryType : Mutate_Type<"Entry", "entry"> {
  let summary = "A handle to an entry";
  let description = [{
    A handle to one fuzzing input represented as IR. The input itself is
    generic MLIR; the mutate dialect does not type its contents.

    Value semantics: entries are immutable. Mutation ops produce new
    entries; a registered entry is never modified in place.

    Type parameters carry no payload: entry identity lives in the `hash`
    attribute of the defining op, not in the type, so that the same type
    is produced regardless of content and type equivalence stays stable.
  }];
  let assemblyFormat = "";
}

#endif // MUTATE_TYPES
