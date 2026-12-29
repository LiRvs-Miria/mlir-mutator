// A pre-scheduled action (carrying its primitive program) passes through
// the conversion unchanged; the lowering resolves the target from the
// handle chain and executes the program.
// RUN: mutator-mlir -p 'builtin.module(mutate.module(strategy-bitflip-convert,strategy-bitflip))' %s | FileCheck %s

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
    %3 = strategy.bitflip %2 : !mutate.op {
      %a = strategy.get_attribute %2 : !strategy.attr
      strategy.change_attribute %2, %a
    }
    %4 = mutate.rewrite %3, %0 : !mutate.entry
    %5 = mutate.check_mutated %4, %0 : !mutate.result
  }
}

// CHECK: arith.constant false
