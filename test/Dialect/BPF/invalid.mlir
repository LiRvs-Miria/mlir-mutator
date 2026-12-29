// RUN: mutator-ebpf-opt -verify-diagnostics -split-input-file %s

// expected-error@+1 {{v0 admits a single bpf.func per module}}
bpf.module @bad cpu = 4 {
  bpf.func @f {
    bpf.exit
  }
  bpf.func @g {
    bpf.exit
  }
}

// -----

// expected-error@+1 {{image must be a multiple of 8 bytes}}
bpf.lift image = "abc" {
  bpf.module @m cpu = 1 {
    bpf.func @f {
      bpf.exit
    }
  }
}

// -----

// expected-error@+1 {{must hold exactly one bpf.module op}}
bpf.lift image = "12345678" {
  bpf.func @f {
    bpf.exit
  }
}

// -----

bpf.module @bad cpu = 4 {
  bpf.func @f {
    // expected-error@+1 {{dst is outside the 4-bit register field}}
    bpf.mov64.ri dst = 16, imm = 0
    bpf.exit
  }
}

// -----

bpf.module @bad cpu = 4 {
  bpf.func @f {
  ^bb0:
    // expected-error@+1 {{fallthrough must be the next block}}
    bpf.jne64.ri dst = 1, imm = 0, ^bb1, ^bb2
  ^bb1:
    bpf.exit
  ^bb2:
    bpf.exit
  }
}

// -----

bpf.module @bad cpu = 1 {
  bpf.func @f {
  ^bb0:
    // expected-error@+1 {{requires cpu v2}}
    bpf.jne32.ri dst = 1, imm = 0, ^bb1, ^bb1
  ^bb1:
    bpf.exit
  }
}
