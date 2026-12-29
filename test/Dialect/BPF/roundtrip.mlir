// RUN: mutator-ebpf-opt -split-input-file %s | FileCheck %s

// CHECK-LABEL: bpf.module @prog cpu = 4 {
// CHECK:         bpf.func @main {
// CHECK:           bpf.mov64.ri dst = 1, imm = 42
// CHECK:           bpf.add64.rr dst = 3, src = 1
// CHECK:           bpf.lddw dst = 2, imm = 7
// CHECK:           bpf.ldxw.rr dst = 4, src = 10, off = -8
// CHECK:           bpf.stw.ri dst = 10, off = -4, imm = 1
// CHECK:           bpf.stxdw.rr dst = 10, src = 3, off = -16
// CHECK:           bpf.jne64.ri dst = 1, imm = 0, ^bb2, ^bb1
// CHECK:         ^bb1:
// CHECK:           bpf.call imm = 6
// CHECK:           bpf.ja ^bb2
// CHECK:         ^bb2:
// CHECK:           bpf.exit
bpf.module @prog cpu = 4 {
  bpf.func @main {
  ^bb0:
    bpf.mov64.ri dst = 1, imm = 42
    bpf.add64.rr dst = 3, src = 1
    bpf.lddw dst = 2, imm = 7
    bpf.ldxw.rr dst = 4, src = 10, off = -8
    bpf.stw.ri dst = 10, off = -4, imm = 1
    bpf.stxdw.rr dst = 10, src = 3, off = -16
    bpf.jne64.ri dst = 1, imm = 0, ^bb2, ^bb1
  ^bb1:
    bpf.call imm = 6
    bpf.ja ^bb2
  ^bb2:
    bpf.exit
  }
}

// -----

// CHECK-LABEL: bpf.lift image = "12345678" {
// CHECK:         bpf.module @m cpu = 1 {
// CHECK:           bpf.func @f {
// CHECK:             bpf.exit
// CHECK-LABEL: bpf.emit image = "\95\00\00\00\00\00\00\00" {
// CHECK:         bpf.module @m cpu = 2 {
// CHECK:           bpf.func @f {
// CHECK:             bpf.exit
bpf.lift image = "12345678" {
  bpf.module @m cpu = 1 {
    bpf.func @f {
      bpf.exit
    }
  }
}
bpf.emit image = "\95\00\00\00\00\00\00\00" {
  bpf.module @m cpu = 2 {
    bpf.func @f {
      bpf.exit
    }
  }
}
