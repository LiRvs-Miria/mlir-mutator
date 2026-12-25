// RUN: mutator-mlir --mutate --mutation-rng-seed=0 %s > %t.a 2>/dev/null
// RUN: mutator-mlir --mutate --mutation-rng-seed=0 %s > %t.b 2>/dev/null
// RUN: diff %t.a %t.b
// RUN: mutator-mlir --mutate --mutation-rng-seed=0 %s 2>&1 | FileCheck %s

// CHECK: arith.constant dense<> : tensor<0xi32>
// CHECK: return

module {
  func.func @f() -> tensor<0xi32> {
    %0 = arith.constant dense<> : tensor<0xi32>
    return %0 : tensor<0xi32>
  }
}
