// RUN: mutator-mlir --mutate --mutation-rng-seed=0 %s | FileCheck %s

// CHECK: func.func @f() -> tensor<3xi32> {
// CHECK-NOT: dense<[1, 2, 3]> : tensor<3xi32>
// CHECK:   return %{{.+}} : tensor<3xi32>

module {
  func.func @f() -> tensor<3xi32> {
    %0 = arith.constant dense<[1, 2, 3]> : tensor<3xi32>
    return %0 : tensor<3xi32>
  }
}
