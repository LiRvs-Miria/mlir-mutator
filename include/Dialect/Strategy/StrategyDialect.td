//===- StrategyDialect.td - Strategy dialect ----------------*- tablegen -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef STRATEGY_DIALECT
#define STRATEGY_DIALECT

include "mlir/IR/OpBase.td"

//===----------------------------------------------------------------------===//
// Strategy dialect definition.
//===----------------------------------------------------------------------===//

def Strategy_Dialect : Dialect {
    let name = "strategy";
    let summary = "Mutation action vocabulary.";
    let description = [{
        Mutation actions and their primitives: conversion expands bitflip
        actions into attribute primitives and law-walk recipes into law
        primitives, and the plan lowering pass executes those primitives.
    }];
    let cppNamespace = "::mlir::mutator";

    let useDefaultOperationRegistration = 1;
    let hasTypes = 1;
    let hasInitializer = 0;
}

#endif // STRATEGY_DIALECT
