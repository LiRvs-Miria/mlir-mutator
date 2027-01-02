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
    the scheduling pass fills the plan slot, the conversion pass fills
    the scheduled action's primitive program, and the lowering pass
    interprets the plan, executing the actions.
  }];

  let arguments = (ins ConfinedAttr<I64Attr, [IntNonNegative]>:$rng_seed,
                       DefaultValuedAttr<ConfinedAttr<I64Attr, [IntNonNegative]>,
                                         "1">:$max_steps);
  let regions = (region SizedRegion<1>:$body);

  let assemblyFormat =
      "`rng_seed` `=` $rng_seed (`max_steps` `=` $max_steps^)? $body attr-dict";
}

def Mutate_EntryOp : Mutate_Op<"entry", [NoTerminator,
                                        DeclareOpInterfaceMethods<MemoryEffectsOpInterface>]> {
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

def Mutate_ScheduleOp : Mutate_Op<"schedule",
                                  [DeclareOpInterfaceMethods<MemoryEffectsOpInterface>]> {
  let summary = "generic strategy scheduling slot of the plan chain";
  let description = [{
    Marks where the target operation gets handed to a strategy. The
    scheduling pass (`mutate-implement`) rewrites this op into a concrete
    action op from the strategy dialect (currently hardcoded to
    `strategy.bitflip`); the conversion pass rewrites the action into its
    primitive operations and the lowering pass executes them.
    Feedback-driven scheduling later makes that choice ahead of the
    scheduling pass.
  }];

  let arguments = (ins Mutate_OpType:$op);
  let results = (outs Mutate_OpType:$result);

  let assemblyFormat = "$op attr-dict `:` type($result)";
}

def Mutate_RandomizeOp : Mutate_Op<"randomize",
                                   [DeclareOpInterfaceMethods<MemoryEffectsOpInterface>]> {
  let summary = "shuffle the entry's candidate operations";
  let description = [{
    Declares the uniform randomization over the candidate operations of
    an entry; the consuming action lowering resolves it to a seeded
    shuffle under the plan seed. The list order is the selection order.
  }];

  let arguments = (ins Mutate_EntryType:$entry);
  let results = (outs Mutate_OpListType:$op_list);

  let assemblyFormat = "$entry attr-dict `:` type($op_list)";
}

def Mutate_MaxStepsOp : Mutate_Op<"max_steps", [Pure]> {
  let summary = "the plan's iteration budget as a value";
  let description = [{
    Produces the enclosing plan's iteration budget (the `max_steps`
    attribute) as an SSA value, so that `mutate.for_each` consumes it as
    dataflow instead of reading the attribute.
  }];

  let arguments = (ins);
  let results = (outs I64:$steps);

  let assemblyFormat = "attr-dict `:` type($steps)";
}

def Mutate_ForEachOp : Mutate_Op<"for_each", [NoTerminator,
                                              DeclareOpInterfaceMethods<MemoryEffectsOpInterface>]> {
  let summary = "execute the body over the first bound candidates";
  let description = [{
    Binds the block argument to each of the first `bound` candidates of
    the shuffled list (uniform sampling without replacement) and executes
    the body region per target. The body is a per-target plan fragment:
    its scheduled actions are rewritten into primitives by the conversion
    pass and executed by the lowering pass against the bound target. The
    result is the executed target list, feeding `mutate.rewrite`.
  }];

  let arguments = (ins Mutate_OpListType:$list, I64:$bound);
  let regions = (region SizedRegion<1>:$body);
  let results = (outs Mutate_OpListType:$executed);

  let hasVerifier = 1;
  let assemblyFormat = "$list `,` $bound attr-dict `:` type($executed) $body";
}

def Mutate_RewriteOp : Mutate_Op<"rewrite",
                                 [DeclareOpInterfaceMethods<MemoryEffectsOpInterface>]> {
  let summary = "write the mutated operations back into their entry";
  let description = [{
    Realizes the mutated operations on the entry's working module and
    produces the resulting entry handle. The executing pass applies the
    edits in place on the working copy; the resulting entry's content
    digest reflects the updated body.
  }];

  let arguments = (ins Mutate_OpListType:$ops, Mutate_EntryType:$entry);
  let results = (outs Mutate_EntryType:$result);

  let assemblyFormat = "$ops `,` $entry attr-dict `:` type($result)";
}

def Mutate_CheckMutatedOp : Mutate_Op<"check_mutated",
                                      [DeclareOpInterfaceMethods<MemoryEffectsOpInterface>]> {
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
