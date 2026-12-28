// RUN: mutator-mlir --pass-pipeline 'builtin.module(mutator-arith-law-walk{rng-seed=42})' %s > %t.a 2>/dev/null
// RUN: mutator-mlir --pass-pipeline 'builtin.module(mutator-arith-law-walk{rng-seed=42})' %s > %t.b 2>/dev/null
// RUN: diff %t.a %t.b

module {
  func.func @f() -> i32 {
    %a = arith.constant 3 : i32
    %z = arith.constant 0 : i32
    %one = arith.constant 1 : i32
    %0 = arith.addi %a, %z : i32
    %1 = arith.subi %a, %a : i32
    %2 = arith.muli %0, %one : i32
    return %2 : i32
  }
}

// Three candidates enter the pool; the seeded draw must pick the same
// one on both runs, so the outputs are byte-identical (the
// mutate-transform.mlir determinism pattern).
