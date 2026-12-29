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
    Strategy_Op<"bitflip", [NoTerminator, SingleBlock,
                            DeclareOpInterfaceMethods<MemoryEffectsOpInterface>]> {
  let summary = "flip one value attribute of the selected constant-like op";
  let description = [{
    Declares the bitflip action over the target operation. The scheduling
    pass rewrites the plan slot into this op, the conversion pass fills
    the body region with the action's primitive program
    (`strategy.get_attribute` + `strategy.change_attribute`), and the
    `strategy-bitflip` lowering pass resolves the target and executes the
    program against it. A hand-written plan may carry the primitive
    program directly. The op itself does not touch the target.
  }];

  let arguments = (ins Mutate_OpType:$op);
  let regions = (region SizedRegion<1>:$body);
  let results = (outs Mutate_OpType:$result);

  let extraClassDeclaration = [{
    /// Whether the action can flip this op; the lowering pass invokes it
    /// when collecting candidates.
    static bool admits(::mlir::Operation *target);
  }];

  let hasVerifier = 1;
  let assemblyFormat = "$op attr-dict `:` type($result) $body";
}

// The primitive level: one op per step of the action program.

def Strategy_GetAttributeOp :
    Strategy_Op<"get_attribute",
                [DeclareOpInterfaceMethods<MemoryEffectsOpInterface>]> {
  let summary = "draw one flippable value attribute of the target";
  let description = [{
    Pre-predicate of the action program: requires a ConstantLike target
    whose constant value is flippable and present as an attribute of the
    op. The `strategy-bitflip` lowering pass draws one of the same-valued
    attributes uniformly under the plan seed and binds the handle.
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
    Post-predicate of the action program: applies one seeded flip to the
    drawn attribute, re-checks the target op invariants, and restores the
    original value when they no longer hold. Executed by the
    `strategy-bitflip` lowering pass; failure short-circuits the action.
  }];

  let arguments = (ins Mutate_OpType:$op, Strategy_AttrType:$attr);

  let assemblyFormat = "$op `,` $attr attr-dict";
}

#endif // STRATEGY_OPS
