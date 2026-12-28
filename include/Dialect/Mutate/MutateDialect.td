//===- MutateDialect.td - Mutate dialect -----------------------*- tablegen -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef MUTATE_DIALECT
#define MUTATE_DIALECT

include "mlir/IR/OpBase.td"

//===----------------------------------------------------------------------===//
// Mutate dialect definition.
//===----------------------------------------------------------------------===//

def Mutate_Dialect : Dialect {
    let name = "mutate";
    let summary = "A fuzzing mutation dialect.";
    let description = [{
        Fuzzing inputs represented as IR. Mutation is pass work over typed
        structure, not byte shoveling.
    }];
    let cppNamespace = "::mlir::mutator";

    let useDefaultOperationRegistration = 1;
    let hasTypes = 1;
    let hasInitializer = 0;
}

#endif // MUTATE_DIALECT
