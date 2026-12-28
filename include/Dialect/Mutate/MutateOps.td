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

// Not `Mutate_ModuleOp`: a `mutator::ModuleOp` class name would shadow
// `::mlir::ModuleOp` across the tree (pass roots, engine roots).
def Mutate_PlanModuleOp : Mutate_Op<"module", [IsolatedFromAbove, NoRegionArguments,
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

def Mutate_BitflipOp : Mutate_Op<"bitflip", [Pure]> {
  let summary = "declare a bitflip mutation of the selected operation";
  let description = [{
    Declares that one flippable value attribute of the target operation
    gets one seeded flip. The op does not resolve the target and does
    not perform the flip.

    Applicability is the execution predicate owned by this op:
    `BitflipOp::matches` is the pre-predicate (ConstantLike target,
    flippable value attribute present as an attribute of the op); the
    implementation pass applies the drawn flip through
    `BitflipOp::applyFlip`, the post-predicate that re-checks the op
    invariants and restores the original value when they no longer
    hold.
  }];

  let arguments = (ins Mutate_OpType:$op);
  let results = (outs Mutate_OpType:$result);

  let extraClassDeclaration = [{
    /// Whether the flip can apply to `op` (the pre-predicate).
    static bool matches(Operation *op);

    /// Set `name` to `flipped`, restoring `original` if the op
    /// invariants then fail (the post-predicate).
    static bool applyFlip(Operation *op, StringAttr name,
                          Attribute original, Attribute flipped);
  }];

  let assemblyFormat = "$op attr-dict `:` type($result)";
}

def Mutate_RandomizeOp : Mutate_Op<"randomize", [Pure]> {
  let summary = "shuffle the entry's candidate operations";
  let description = [{
    Declares the uniform randomization over the candidate operations of
    an entry; the implementation pass resolves it to a seeded shuffle.
    The list order is the selection order.
  }];

  let arguments = (ins Mutate_EntryType:$entry);
  let results = (outs Mutate_OpListType:$op_list);

  let assemblyFormat = "$entry attr-dict `:` type($op_list)";
}

def Mutate_FrontOp : Mutate_Op<"front", [Pure]> {
  let summary = "select the first candidate of the shuffled list";
  let description = [{
    Takes the head of an `!mutate.op_list` produced by
    `mutate.randomize`; with a uniformly shuffled list this equals
    drawing one target operation uniformly.
  }];

  let arguments = (ins Mutate_OpListType:$list);
  let results = (outs Mutate_OpType:$result);

  let assemblyFormat = "$list attr-dict `:` type($result)";
}

def Mutate_RewriteOp : Mutate_Op<"rewrite", [Pure]> {
  let summary = "write the mutated operation back into its entry";
  let description = [{
    Produces the entry value holding the mutated module: a functional
    new value over the original entry. The implementation realizes it
    as an in-place update of the interpreter's working copy; the new
    entry's `hash` is the content digest of the new body.
  }];

  let arguments = (ins Mutate_OpType:$op, Mutate_EntryType:$entry);
  let results = (outs Mutate_EntryType:$result);

  let assemblyFormat = "$op `,` $entry attr-dict `:` type($result)";
}

def Mutate_CheckMutatedOp : Mutate_Op<"check_mutated", [Pure]> {
  let summary = "compare the rewritten entry against the original";
  let description = [{
    Compares the content digests of the rewritten entry and the
    original entry. A digest mismatch means the plan committed a
    mutation and the result carries the mutated module content; equal
    digests, or a failed execution predicate, yield an empty result
    that the custom-mutator hook rejects without writing.
  }];

  let arguments = (ins Mutate_EntryType:$mutated, Mutate_EntryType:$original);
  let results = (outs Mutate_ResultType:$result);

  let assemblyFormat = "$mutated `,` $original attr-dict `:` type($result)";
}

#endif // MUTATE_OPS
