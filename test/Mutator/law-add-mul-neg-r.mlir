// RUN: mutator-opt --pass-pipeline 'builtin.module(mutator-arith-law-walk{rng-seed=42})' %s | FileCheck %s

module {
  func.func @f(%arg0: i32, %arg1: i32) -> i32 {
    %neg = arith.constant -1 : i32
    %m = arith.muli %neg, %arg1 : i32
    %0 = arith.addi %arg0, %m : i32
    return %0 : i32
  }
}

// add-mul-neg-r: addi(x, muli(-1, y)) rewrites to subi(x, y); muli and
// the neg constant stay printed as dead code.
// CHECK-LABEL: func.func @f
// CHECK-NOT: arith.addi
// CHECK: arith.muli %c-1_i32, %arg1 : i32
// CHECK: arith.subi %arg0, %arg1 : i32
// CHECK: return
