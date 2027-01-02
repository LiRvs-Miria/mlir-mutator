//===- StrategyTypes.td - Strategy dialect types ----------*- tablegen -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef STRATEGY_TYPES
#define STRATEGY_TYPES

include "mlir/IR/AttrTypeBase.td"
include "Dialect/Strategy/StrategyDialect.td"

//===----------------------------------------------------------------------===//
// Strategy type definitions
//===----------------------------------------------------------------------===//

class Strategy_Type<string name, string typeMnemonic, list<Trait> traits = []>
    : TypeDef<Strategy_Dialect, name, traits> {
  let mnemonic = typeMnemonic;
}

def Strategy_AttrType : Strategy_Type<"Attr", "attr"> {
  let summary = "a drawn attribute handle";
  let description = [{
    Handle to one attribute drawn from the target operation by
    `strategy.get_attribute`; consumed by `strategy.change_attribute`.
    The type carries no payload.
  }];
  let assemblyFormat = "";
}

def Strategy_LawType : Strategy_Type<"Law", "law"> {
  let summary = "a drawn law application handle";
  let description = [{
    Handle to one law application (a target operation and one matching law)
    drawn from an entry by `strategy.get_law`; consumed by
    `strategy.apply_law`. The type carries no payload.
  }];
  let assemblyFormat = "";
}

#endif // STRATEGY_TYPES
