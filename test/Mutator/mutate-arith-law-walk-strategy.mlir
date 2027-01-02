// REQUIRES: statistics
// RUN: mutator-mlir-opt --mutator-stats --pass-pipeline='builtin.module(mutate-module{strategy=arith-law-walk max-steps=3 rng-seed=7})' %s > %t.out 2> %t.err
// RUN: FileCheck %s --check-prefix=OUT < %t.out
// RUN: FileCheck %s --check-prefix=STATS < %t.err
// RUN: mutator-mlir-opt --pass-pipeline='builtin.module(mutate-build-plan)' %s | FileCheck %s --check-prefix=BUILD
// RUN: mutator-mlir-opt --pass-pipeline='builtin.module(mutate-build-plan,mutate.module(mutate-implement{strategy=arith-law-walk}))' %s | FileCheck %s --check-prefix=PLAN
// RUN: not mutator-mlir-opt --pass-pipeline='builtin.module(mutate-module{strategy=bogus})' %s 2>&1 | FileCheck %s --check-prefix=BADSTRATEGY
// RUN: not mutator-mlir-opt --pass-pipeline='builtin.module(mutate-build-plan,mutate.module(mutate-implement{strategy=bogus}))' %s 2>&1 | FileCheck %s --check-prefix=BADSTRATEGY

// BADSTRATEGY: bogus

// OUT-LABEL: func.func @f(
// OUT: %0 = arith.addi %arg0, %arg1 : i32
// OUT-NEXT: return %0 : i32
// OUT-NOT: mutate.

// STATS: 3 attempts - Number of mutation attempts
// STATS: 3 hits - Number of successful mutations
// STATS: 0 restores - Number of mutations restored

// BUILD-LABEL: mutate.module
// BUILD-NEXT: %[[ENTRY:[0-9]+]] = mutate.entry
// BUILD-NOT: mutate.randomize
// BUILD-NOT: mutate.for_each
// BUILD-NOT: mutate.check_mutated

// PLAN-LABEL: mutate.module
// PLAN: %[[ENTRY:[0-9]+]] = mutate.entry
// PLAN-NOT: mutate.randomize
// PLAN-NOT: mutate.max_steps
// PLAN-NOT: mutate.for_each
// PLAN-NOT: mutate.schedule
// PLAN-NOT: mutate.rewrite
// PLAN: mutate.apply_pass "arith-law-walk-convert" %[[ENTRY]] options = {"max-steps" = 1 : i64, "rng-seed" = 0 : i64} : !mutate.entry
// PLAN-NEXT: %{{.+}} = mutate.check_mutated %[[ENTRY]], %[[ENTRY]] : !mutate.result
// PLAN-NOT: mutate.randomize
// PLAN-NOT: mutate.for_each
// PLAN-NOT: mutate.rewrite

module {
  func.func @f(%arg0: i32, %arg1: i32) -> i32 {
    %c0 = arith.constant 0 : i32
    %0 = arith.addi %arg0, %c0 : i32
    %1 = arith.addi %0, %arg1 : i32
    return %1 : i32
  }
}
