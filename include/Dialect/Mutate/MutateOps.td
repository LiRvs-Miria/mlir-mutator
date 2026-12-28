//===- MutateOps.td - Mutate dialect ops -----------------------*- tablegen -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef MUTATE_OPS
#define MUTATE_OPS

include "Dialect/Mutate/MutateDialect.td"
include "Dialect/Mutate/MutateTypes.td"
include "mlir/Interfaces/SideEffectInterfaces.td"
include "mlir/IR/CommonAttrConstraints.td"

//===----------------------------------------------------------------------===//
// Base mutate operation definition.
//===----------------------------------------------------------------------===//

class Mutate_Op<string mnemonic, list<Trait> traits = []> :
        Op<Mutate_Dialect, mnemonic, traits>;

//===----------------------------------------------------------------------===//
// Mutate op definitions.
//===----------------------------------------------------------------------===//

def Mutate_ModuleOp : Mutate_Op<"module", [IsolatedFromAbove, NoRegionArguments,
                                           NoTerminator]> {
  let summary = "outer container of one mutation plan";
  let description = [{
    Wraps one whole mutation plan: a seeded, declarative pipeline over
    entries. The `rng_seed` attribute seeds every stochastic choice of
    the plan (`mutate.randomize`); the same plan and seed resolve to the
    same outcome.

    The op is a declaration: it does not perform the mutation itself;
    the implementation pass interprets the region.
  }];

  let arguments = (ins ConfinedAttr<I64Attr, [IntNonNegative]>:$rng_seed);
  let regions = (region SizedRegion<1>:$body);

  let assemblyFormat = "`rng_seed` `=` $rng_seed $body attr-dict";
}

def Mutate_EntryOp : Mutate_Op<"entry", [Pure, NoTerminator]> {
  let summary = "an entry holding one fuzzing input module";
  let description = [{
    Wraps one fuzzing input in its single body region. The input itself is
    generic MLIR and is recorded verbatim, the way it was loaded.

    Ledger semantics: the op records that this input exists as an
    entry; it does not perform any work. The `hash` attribute is the
    content identity of the entry: the hex-encoded SHA-1 digest of the
    input bytes. It is stable across LLVM versions and is the intended
    deduplication key for corpus and campaign ledgers.
  }];

  let arguments = (ins StrAttr:$hash);
  let regions = (region SizedRegion<1>:$body);
  let results = (outs Mutate_EntryType:$entry);

  let assemblyFormat =
      "`<` `hash` `=` $hash `>` $body attr-dict `:` type($entry)";
  let hasVerifier = 1;
}

def Mutate_BitflipOp : Mutate_Op<"bitflip", [Pure, NoTerminator]> {
  let summary = "records a bitflip mutation of an entry";
  let description = [{
    Ledger op: records that a new entry was derived from `input` by the
    bitflip mutation strategy. The op does not perform the mutation;
    mutation transforms run as passes over the input. The body region
    holds the mutated module.

    `input` is never modified: value semantics, the new entry is a new
    value.
  }];

  let arguments = (ins Mutate_EntryType:$input, StrAttr:$hash);
  let regions = (region SizedRegion<1>:$body);
  let results = (outs Mutate_EntryType:$entry);

  let assemblyFormat =
      "$input `<` `hash` `=` $hash `>` $body attr-dict `:` type($entry)";
  let hasVerifier = 1;
}

#endif // MUTATE_OPS
