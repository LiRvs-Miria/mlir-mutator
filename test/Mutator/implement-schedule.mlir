// The scheduling pass rewrites the generic `mutate.schedule` slot into
// `strategy.bitflip` (hardcoded choice for now); conversion fills its
// primitive program; the lowering executes it. One candidate and a
// one-bit value keep the outcome seed-independent.
// RUN: mutator-mlir -p 'builtin.module(mutate.module(mutate-implement,strategy-bitflip-convert,strategy-bitflip))' %s | FileCheck %s

module {
  mutate.module rng_seed = 0 {
    %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
      builtin.module {
        func.func @f() {
          %c = arith.constant true
          return
        }
      }
    } : !mutate.entry
    %1 = mutate.randomize %0 : !mutate.op_list
    %2 = mutate.front %1 : !mutate.op
    %3 = mutate.schedule %2 : !mutate.op
    %4 = mutate.rewrite %3, %0 : !mutate.entry
    %5 = mutate.check_mutated %4, %0 : !mutate.result
  }
}

// CHECK: arith.constant false
// CHECK: strategy.bitflip %{{.+}} : !mutate.op {
// CHECK: %{{.+}} = strategy.get_attribute %{{.+}} : !strategy.attr
// CHECK: strategy.change_attribute %{{.+}}, %{{.+}}
