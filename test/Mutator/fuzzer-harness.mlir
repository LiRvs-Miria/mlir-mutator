// The standalone custom mutator harness runs the libFuzzer hook and prints
// the same mutated module as mutator-mlir-opt for the same seed.
// diff -I ignores blank lines: MlirOptMain appends mlir-opt's standard
// trailing blank line whereas the raw hook buffer has none.
// RUN: mutator-mlir-fuzzer %s -ignore_remaining_args=1 --mutation-rng-seed=0 2> %t.err > %t.harness
// RUN: mutator-mlir-opt --mutation-rng-seed=0 %s > %t.opt
// RUN: diff -I '^\s*$' %t.harness %t.opt
// RUN: FileCheck %s --check-prefix=ERR < %t.err
// RUN: printf 'not mlir\n' > %t.bad
// RUN: not mutator-mlir-fuzzer %t.bad 2> %t.bad.err
// RUN: FileCheck %s --check-prefix=BAD < %t.bad.err
// RUN: printf 'module {\n}' > %t.same
// RUN: not mutator-mlir-fuzzer %t.same -ignore_remaining_args=1 --mutation-rng-seed=0 2> %t.same.err
// RUN: FileCheck %s --check-prefix=SAME < %t.same.err
// Unchanged input with a trailing newline must also be rejected.
// RUN: printf 'module {\n  func.func @f() {\n    return\n  }\n}\n' > %t.same_nl
// RUN: not mutator-mlir-fuzzer %t.same_nl -ignore_remaining_args=1 --mutation-rng-seed=0 2> %t.same_nl.err
// RUN: FileCheck %s --check-prefix=SAME < %t.same_nl.err

// ERR: *** This tool was not linked to libFuzzer.
// BAD: no mutation produced
// SAME: mutator-mlir-fuzzer: no mutation produced

module {
  func.func @f() {
    %cst = arith.constant 1.0 : f32
    return
  }
}
