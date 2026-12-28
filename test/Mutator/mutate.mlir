// RUN: mutator-mlir --mutate %s | FileCheck %s

// CHECK: module {
// CHECK:   func.func @f(%arg0: i32) -> i32 {
// CHECK:     arith.constant 4194305 : i32
// CHECK-NOT: arith.constant 1 : i32
// CHECK:     arith.addi %{{.+}}, %{{.+}} : i32
// CHECK:     return %{{.+}} : i32
module {
  func.func @f(%arg0: i32) -> i32 {
    %1 = arith.constant 1 : i32
    %2 = arith.addi %arg0, %1 : i32
    return %2 : i32
  }
}
