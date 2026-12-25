// RUN: mutator-mlir --pass-pipeline 'builtin.module(mutator-arith-law-walk{rng-seed=42})' %s | FileCheck %s

module {
  func.func @f(%arg0: i64) -> i32 {
    %e = arith.extsi %arg0 : i64 to i128
    %0 = arith.trunci %e : i128 to i32
    return %0 : i32
  }
}

// trunci(extsi(x)) rewrites to trunci(x) when bits(dst) <= bits(src);
// the extsi stays printed as dead code.
// CHECK-LABEL: func.func @f
// CHECK: arith.trunci %arg0 : i64 to i32
// CHECK: return
