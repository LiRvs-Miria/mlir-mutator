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
    entries. The `rng_seed` attribute seeds the plan RNG used by plan
    interpreters (`mutate.randomize` and attribute primitives); the same
    plan and seed resolve to the same outcome.

    The op is a declaration: it does not perform the mutation itself.
    `mutate-implement` populates and schedules the plan body, conversion
    passes lower scheduled actions into primitives or leaf recipes, and
    the lowering pass interprets the plan by executing it.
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
    entry's content identity: the hex-encoded SHA-1 digest of the inner
    `builtin.module` text. It is stable across LLVM versions and is the
    intended deduplication key for corpus and campaign ledgers.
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
    scheduling pass (`mutate-implement`) fills the slot according to its
    `strategy` option: `strategy.bitflip` (the default), lowered to
    attribute primitives, or a leaf pass recipe for non-bitflip
    strategies. The lowering pass executes the resulting schedule.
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
  let summary = "execute the body over up to bound live candidates";
  let description = [{
    Walks the candidate list in order, skipping candidates that are no
    longer live without spending budget, and binds the block argument to
    up to `bound` live candidates (one unit of budget per bound candidate).
    The body is a per-target plan fragment: its scheduled actions are
    rewritten into primitives by the conversion pass and executed by the
    lowering pass against the bound target. An edit reverted in the body
    stops the remaining body operations for that candidate without
    refunding budget. The result is the list of bound candidates in visit
    order, feeding `mutate.rewrite`.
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
    Produces an entry handle for the current mutated state of `entry` and
    records the working module's content digest on that handle. `ops`
    identifies the candidate list whose edits produced this state; the
    payload module has already been edited in place.
  }];

  let arguments = (ins Mutate_OpListType:$ops, Mutate_EntryType:$entry);
  let results = (outs Mutate_EntryType:$result);

  let assemblyFormat = "$ops `,` $entry attr-dict `:` type($result)";
}

def Mutate_CheckMutatedOp : Mutate_Op<"check_mutated",
                                      [DeclareOpInterfaceMethods<MemoryEffectsOpInterface>]> {
  let summary = "compare the mutated entry against the original";
  let description = [{
    Compares the current content digest of the `mutated` entry's working
    module with the content digest recorded on the `original` handle
    (captured when `mutate.entry` was bound), and sets `committed` to true
    when they differ (the result carries the mutated entry's module
    content) and to false when they match (an empty result). Passing the
    same entry handle as both operands compares its current content with
    its initial content. An empty result commits nothing and is rejected
    without writing by the custom-mutator hook.
  }];

  let arguments = (ins Mutate_EntryType:$mutated, Mutate_EntryType:$original,
                       DefaultValuedAttr<BoolAttr, "false">:$committed);
  let results = (outs Mutate_ResultType:$result);

  let assemblyFormat =
      "$mutated `,` $original (`committed` `=` $committed^)? attr-dict `:` type($result)";
}

def Mutate_ApplyPassOp : Mutate_Op<"apply_pass",
                                  [DeclareOpInterfaceMethods<MemoryEffectsOpInterface>]> {
  let summary = "request a strategy recipe or registered pass on a payload target";
  let description = [{
    Names a strategy recipe or a registered pass/pipeline to apply to the
    payload operation referenced by `target` with `options`.
    `mutate-recipe-convert` expands the strategy recipe names `"bitflip"`
    and `"arith-law-walk"` into plan primitives (drawing step count and seed
    from the enclosing plan's `max_steps` and `rng_seed`). Any remaining
    `mutate.apply_pass` is executed by `mutate-execute-plan`: it runs the
    registered pass or pipeline named by `pass_name` on `target`, which
    must be inside an entry's payload module (or be that module itself)
    and isolated from above; schedule operations are not valid targets.
    The payload is modified in place.
  }];

  let arguments = (ins AnyTypeOf<[Mutate_EntryType, Mutate_OpType]>:$target,
                       StrAttr:$pass_name,
                       DefaultValuedAttr<DictionaryAttr, "{}">:$options);
  let assemblyFormat =
      "$pass_name $target (`options` `=` $options^)? attr-dict `:` type($target)";
  let hasVerifier = 1;
}

#endif // MUTATE_OPS
