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

    Handle semantics: an entry value names one working module during plan
    execution. Mutation acts on that working module through handles;
    `hash` records the entry's initial content digest for the ledger.

    Type parameters carry no payload: entry identity lives in the `hash`
    attribute of the defining op, not in the type, so that the same type
    is produced regardless of content and type equivalence stays stable.
  }];
  let assemblyFormat = "";
}

def Mutate_OpType : Mutate_Type<"Op", "op"> {
  let summary = "a symbolic handle to one operation";
  let description = [{
    A handle to one operation inside an entry's module body. The handle
    stays symbolic in the plan IR: verification does not resolve it,
    and the implementation pass resolves it deterministically from the
    defining chain (walk-order index). The type carries no payload.
  }];
  let assemblyFormat = "";
}

def Mutate_OpListType : Mutate_Type<"OpList", "op_list"> {
  let summary = "the candidate operation list of a mutation plan";
  let description = [{
    The ordered candidate list over an entry's operations, produced by
    `mutate.randomize` and consumed by `mutate.for_each`; the list order is
    the selection order. The type carries no payload.
  }];
  let assemblyFormat = "";
}

def Mutate_ResultType : Mutate_Type<"Result", "result"> {
  let summary = "the outcome of one mutation plan";
  let description = [{
    The outcome of `mutate.check_mutated`: non-empty when its `committed`
    attribute is true (carrying the mutated module content), empty
    otherwise. Lowered to the `LLVMFuzzerCustomMutator` output buffer,
    where an empty result is rejected without writing. The type carries
    no payload.
  }];
  let assemblyFormat = "";
}

#endif // MUTATE_TYPES
