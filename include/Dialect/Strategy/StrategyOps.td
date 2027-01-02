//===- StrategyOps.td - Strategy dialect ops ------------------*- tablegen -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef STRATEGY_OPS
#define STRATEGY_OPS

include "Dialect/Strategy/StrategyDialect.td"
include "Dialect/Strategy/StrategyTypes.td"
include "Dialect/Mutate/MutateTypes.td"
include "mlir/Interfaces/SideEffectInterfaces.td"

//===----------------------------------------------------------------------===//
// Strategy op definitions.
//===----------------------------------------------------------------------===//

class Strategy_Op<string mnemonic, list<Trait> traits = []> :
        Op<Strategy_Dialect, mnemonic, traits>;

// The action level: one op per strategy.

def Strategy_BitflipOp :
    Strategy_Op<"bitflip", [DeclareOpInterfaceMethods<MemoryEffectsOpInterface>,
                            HasParent<"::mlir::mutator::ForEachOp">]> {
  let summary = "flip one value attribute of the selected constant-like op";
  let description = [{
    Declares the bitflip action over the target operation. The scheduling
    pass (`mutate-implement`) rewrites the plan slot into this op, and the
    conversion pass (`strategy-bitflip-convert`) rewrites it into its
    primitive program (`strategy.get_attribute` + `strategy.change_attribute`)
    over the same target handle, and flips one value attribute of the target
    when executed.
  }];

  let arguments = (ins Mutate_OpType:$op);
  let results = (outs Mutate_OpType:$result);

  let hasVerifier = 1;
  let assemblyFormat = "$op attr-dict `:` type($result)";
}

// The primitive level: one op per step of the action program.

def Strategy_GetAttributeOp :
    Strategy_Op<"get_attribute",
                [DeclareOpInterfaceMethods<MemoryEffectsOpInterface>]> {
  let summary = "draw one flippable value attribute of the target";
  let description = [{
    Pre-predicate step of an attribute primitive program: admits
    ConstantLike targets whose constant value is flippable and present as
    an attribute of the op, and draws one of the same-valued attributes
    uniformly under the plan seed, binding the result handle. Executed by
    the plan lowering pass.
  }];

  let arguments = (ins Mutate_OpType:$op);
  let results = (outs Strategy_AttrType:$attr);

  let assemblyFormat = "$op attr-dict `:` type($attr)";
}

def Strategy_ChangeAttributeOp :
    Strategy_Op<"change_attribute",
                [DeclareOpInterfaceMethods<MemoryEffectsOpInterface>]> {
  let summary = "change the drawn attribute with one seeded flip";
  let description = [{
    Post-predicate step of an attribute primitive program: applies one
    seeded flip to the drawn attribute, re-checks the target op invariants,
    and restores the original value when they no longer hold. Executed by
    the plan lowering pass; a failed change short-circuits the remaining
    primitives of the current iteration.
  }];

  let arguments = (ins Mutate_OpType:$op, Strategy_AttrType:$attr);

  let assemblyFormat = "$op `,` $attr attr-dict";
}

// Law primitives: law selection and application over an entry.

def Strategy_GetLawOp :
    Strategy_Op<"get_law",
                [DeclareOpInterfaceMethods<MemoryEffectsOpInterface>]> {
  let summary = "draw one matching law application from an entry";
  let description = [{
    Draws a target operation inside `entry` that currently matches at
    least one law together with one of its matching laws, both uniformly
    under the plan seed, and binds the result handle to that pair. Records
    the drawn law name in `chosen`; `chosen` is left unset when no law
    matches in `entry`, in which case the handle denotes an exhausted draw.
    Executed by the plan lowering pass.
  }];

  let arguments = (ins Mutate_EntryType:$entry, OptionalAttr<StrAttr>:$chosen);
  let results = (outs Strategy_LawType:$law);

  let assemblyFormat = "$entry (`chosen` `=` $chosen^)? attr-dict `:` type($law)";
}

def Strategy_ApplyLawOp :
    Strategy_Op<"apply_law",
                [DeclareOpInterfaceMethods<MemoryEffectsOpInterface>]> {
  let summary = "apply the drawn law on its target operation";
  let description = [{
    Applies the law bound to `law` to its drawn target operation inside
    `entry` and records `outcome` as `"hit"` when the law rewrites the
    target or `"restored"` when the rewrite does not apply. When `law`
    denotes an exhausted draw (or its target is no longer live), performs
    no rewrite and records `"exhausted"` (or `"stale"`) without counting a
    mutation attempt. Executed by the plan lowering pass.
  }];

  let arguments = (ins Mutate_EntryType:$entry, Strategy_LawType:$law,
                       OptionalAttr<StrAttr>:$outcome);

  let assemblyFormat = "$entry `,` $law (`outcome` `=` $outcome^)? attr-dict";
}

#endif // STRATEGY_OPS
