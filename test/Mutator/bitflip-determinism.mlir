// The standard flow (--mutate) is deterministic: same input and seed give
// byte-identical output across runs.
// RUN: mutator-mlir --mutate --mutation-rng-seed=42 %s > %t.a 2>/dev/null
// RUN: mutator-mlir --mutate --mutation-rng-seed=42 %s > %t.b 2>/dev/null
// RUN: diff %t.a %t.b

module {
  func.func @f() -> i32 {
    %a = arith.constant 3 : i32
    %b = arith.constant 5 : i32
    %c = arith.constant 7 : i8
    %0 = arith.addi %a, %b : i32
    return %0 : i32
  }
}
