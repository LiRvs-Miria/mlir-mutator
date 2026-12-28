// RUN: mutator-mlir --mutate --mutation-rng-seed=0 %s | FileCheck %s

// CHECK: func.func @f() {
// CHECK-NOT: arith.constant 1.000000e+00 : f32
// CHECK:   return

module {
  func.func @f() {
    %0 = arith.constant 1.0 : f32
    return
  }
}
