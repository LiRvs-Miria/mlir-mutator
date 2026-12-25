// RUN: mutator-mlir --pass-pipeline 'builtin.module(mutator-arith-law-walk{rng-seed=42})' %s | FileCheck %s

module {
  func.func @f(%arg0: i64) -> i16 {
    %t = arith.trunci %arg0 : i64 to i32
    %0 = arith.trunci %t : i32 to i16
    return %0 : i16
  }
}

// trunci(trunci(x)) -> trunci(x) down to the final width; the inner
// cast stays printed as dead code.
// CHECK-LABEL: func.func @f
// CHECK: arith.trunci %arg0 : i64 to i16
// CHECK: return
