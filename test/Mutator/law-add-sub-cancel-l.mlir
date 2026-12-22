// RUN: mutator-opt --pass-pipeline 'builtin.module(mutator-arith-law-walk{rng-seed=42})' %s | FileCheck %s

module {
  func.func @f() -> i32 {
    %a = arith.constant 5 : i32
    %b = arith.constant 9 : i32
    %s = arith.subi %a, %b : i32
    %0 = arith.addi %s, %b : i32
    return %0 : i32
  }
}

// add-sub-cancel-l: addi(subi(a, b), b) rewrites to a; the inner subi
// stays printed (no canonicalizer runs in the mutator).
// CHECK-LABEL: func.func @f
// CHECK: arith.subi
// CHECK-NOT: arith.addi
// CHECK: return %c5
