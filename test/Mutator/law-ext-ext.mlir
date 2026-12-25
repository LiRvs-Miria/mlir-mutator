// RUN: mutator-mlir --pass-pipeline 'builtin.module(mutator-arith-law-walk{rng-seed=42})' %s | FileCheck %s

module {
  func.func @f(%arg0: i16) -> i64 {
    %e = arith.extsi %arg0 : i16 to i32
    %0 = arith.extsi %e : i32 to i64
    return %0 : i64
  }
}

// extsi(extsi(x)) -> extsi(x) up to the final width; the inner cast
// stays printed as dead code.
// CHECK-LABEL: func.func @f
// CHECK: arith.extsi %arg0 : i16 to i64
// CHECK: return
