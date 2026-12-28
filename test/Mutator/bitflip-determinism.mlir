// RUN: mutator-mlir --pass-pipeline 'builtin.module(mutator-bitflip{rng-seed=42 max-steps=2})' %s > %t.a 2>/dev/null
// RUN: mutator-mlir --pass-pipeline 'builtin.module(mutator-bitflip{rng-seed=42 max-steps=2})' %s > %t.b 2>/dev/null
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

// Three candidates enter the pool, budget two; the seeded draws must pick
// the same candidates and bits on both runs, so the outputs are
// byte-identical (the mutate-transform.mlir determinism pattern).
