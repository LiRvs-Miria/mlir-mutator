# BPF dialect

Design of the `bpf` dialect: an instruction-level representation of one
eBPF program image. The `ebpf` target mutates this IR; the codec lifts
images into it and emits them from it.

Vocabulary: mutation contract, target, fuzz input, executable image and
oracle terms are defined in `../concepts.md` and used here as defined
there.
Related: target integration in `../driver/targets.md`.

## 1. What the dialect represents

A register machine at instruction level: one program image per module,
modelled on the RFC 9669 ISA with CPU versions v1–v4. There is no SSA
form, and the kernel verifier is not modelled; it sits on the oracle
side of the contract.

The encoding is fixed width and complete: 8 bytes per instruction, two
slots for `lddw`. Lift and emit are therefore a codec.

## 2. Scope (v0)

In scope:

- instruction classes ALU, ALU32, JMP, JMP32 (conditional and
  unconditional), CALL (helper), EXIT, LDX, STX, ST, LDDW, within CPU
  v1–v4;
- one function per module (`bpf.func`), helper calls by immediate,
  straight-line CFG;
- the field domain of the encoding: 4-bit register fields, 16-bit
  offset, 32-bit immediate. Registers r11–r15 and writes to r10 are
  representable here; the oracle rejects them.

Out of scope in v0; lift records the reason instead of guessing:

- maps (`ld_map_fd` pseudo instructions), BTF, relocations;
- subprogram pseudo calls, legacy `LD_ABS`/`LD_IND`, atomics;
- more than one function per image; object sections other than program
  text.

What v0 owes is exact round-trip for accepted images and a classified
report for the rest of the corpus.

## 3. Representation

Instruction ops carry the encoding fields as integer attributes:

```mlir
bpf.module @prog cpu = 4 {
  bpf.func @main {
  ^bb0:
    bpf.mov64.ri dst = 1, imm = 42
    bpf.jne64.ri dst = 1, imm = 0, ^bb2, ^bb1
  ^bb1:
    bpf.call imm = 6
    bpf.exit
  ^bb2:
    bpf.exit
  }
}
```

- The block structure is the CFG. Decode splits the stream at branch
  targets and after branches. A conditional jump has two successors,
  branch target and fallthrough, and the fallthrough block is the next
  block in layout. Encode lays the blocks out and recomputes the 16-bit
  offsets relative to the next instruction, so inserting or deleting an
  instruction updates the offsets.
- One op per instruction form (`<class>.<mnemonic>.<form>`, register
  and immediate form where the ISA has both), generated from one
  TableGen source per class. The op name carries the opcode; `dst`,
  `src`, `off` and `imm` are attributes. Opcodes that do not exist
  cannot be written.
- `lddw` is one op with a 64-bit immediate attribute; the codec pairs
  the two slots.
- `cpu` is a module attribute (v1–v4). An image carries no version
  marker; the loader supplies it, so lift takes it as a flag (default
  v4) and records it on the module. Ops gated by a newer CPU are legal
  only when the attribute allows them.

## 4. Boundary operations

The byte boundary is represented in the dialect by two ledger ops, in
the style of the seed dialect: the op carries the boundary document and
does not perform the conversion.

```mlir
bpf.lift image = "<raw bytes>" {
  bpf.module @prog cpu = 4 {
    bpf.func @main() { ... }
  }
}

bpf.emit image = "<raw bytes>" {
  bpf.module @prog cpu = 4 { ... }
}
```

| | `bpf.lift` | `bpf.emit` |
|---|---|---|
| `image` | the bytes the module was lifted from | the bytes the module encodes to |
| body | exactly one `bpf.module` | exactly one `bpf.module` |
| verifier | shape: body form, image length a multiple of 8 | shape and `encodeImage(body) == image` |

`bpf.lift` verifies only the shape. The module inside is what mutation
edits, and after an edit the image is the original input record, not a
claim about the body; the seed dialect's `hash` attribute follows the
same convention. `bpf.emit` is an emitted result and is not mutated in
place, so its verifier checks the image against the body.

`image` is a raw `StringAttr`. Upstream precedents: `llvm.mlir.global`
string initializers and the `#gpu.object` binary parameter are raw
`StringAttr`s. MLIR prints string attributes with
`llvm::printEscapedString` (`\XX` escapes), so any byte sequence
round-trips; no hex or base64 layer is needed. Byte blobs in
`DenseElementAttr` or `DenseResourceElementsAttr` are element arrays for
tensor data, not seed documents.

## 5. Structural verifier and oracle

The dialect verifier checks the rules of the encoding itself: field
ranges, `lddw` pairing, block and terminator rules (jcc fallthrough is
the next block, successors exist, each block ends in a terminator), and
cpu gating.

It does not check verifier semantics: register initialization, `r10`
read-only, r11–r15, bounded loops, helper existence, map validity.
Those are the kernel verifier's verdict and the object of the mutation.
The dialect accepts programs the kernel rejects.

## 6. Codec and entry points

Library, in the dialect library:

- `decodeImage(ArrayRef<uint8_t>, cpu)` returns a `bpf.module` op and
  verifies it structurally;
- `encodeImage(bpf.module op)` returns the byte vector;
- `liftImage(ArrayRef<uint8_t>, cpu)` returns the `bpf.lift` op with
  its module body;
- `emitModule(bpf.module op)` returns the `bpf.emit` op with its image;
- `liftObject(const object::ObjectFile &, SectionRef)` reads program
  sections out of an ELF object via `llvm::object`.

The boundary ops are the interface: a front end calls the codec entry
functions to build `bpf.lift` and `bpf.emit`, and the campaign side
takes the executable image from a `bpf.emit` op's `image` attribute.
Today `mutator-ebpf-opt` (`../driver/targets.md`) is an `MlirOptMain`
front end over `bpf` text IR only and exposes none of these flags yet.
The E4 plan for `mutator-ebpf-opt` adds `--lift` and `--emit` (or
equivalent pass pipelines) for corpus import and debugging, and runs
the eBPF mutation pipeline by default (like `mutator-mlir-opt` runs
`mutate-module` by default) for lift → mutate → emit in one pass — not
through a `--mutate` flag. Whether lift/emit land as flags or passes is
an open question in `../driver/targets.md` (§9).

## 7. Round-trip contract

- `encodeImage(decodeImage(bytes, cpu)) == bytes` for accepted images;
- `decodeImage(encodeImage(op), cpu)` is structurally equal to `op`;
- `bpf.emit` verifies `encodeImage(body) == image`;
- the textual form round-trips the image bytes through the `StringAttr`
  escaping;
- lit and unit tests: golden vectors per instruction form against the
  opcode tables in `include/uapi/linux/bpf.h` and `bpf_common.h`;
  block boundaries (backward jump, jump to the next instruction,
  unreachable block); `lddw` pairing; cpu-gated rejection;
- corpus scan over `tools/testing/selftests/bpf/progs` objects: lift
  may fail, must not crash, and must classify each failure (maps,
  reloc, unsupported class, multiple functions, ...). The report goes
  with the campaign notes, not into CI.

Decided when building the codec (E3):

- Encoding fields an instruction form does not carry must be zero, and
  the `lddw` continuation slot must be canonical (zero opcode,
  registers and offset). Accepted images are the canonical encodings;
  anything else is a classified failure (`non-canonical`), since exact
  byte round-trip is only owed for accepted images.
- An image whose straight-line code runs into a jump target (a block
  with no terminator) is rejected as `missing-terminator`: the dialect
  has no implicit fallthrough edge to a labeled block.
- A jump back at the entry slot is rejected as `bad-jump`: the entry
  block of a region may not have predecessors.
- Jumps into the second slot of an `lddw` are rejected with a class
  (`bad-jump`); reject-with-class, not structural normalization.

## 8. Integration

- The `ebpf` target (`../driver/targets.md`) takes a `bpf.lift`
  document as its fuzz input: it parses the assembly, structurally
  verifies the module body, and the mutation passes edit the module
  inside. The output is the same document shape. Emission wraps the
  module in `bpf.emit`; the campaign side reads the image from that op.
- First strategy set: `mutator-bitflip`, which flips the dialect's
  integer field attributes. Results that break structure are reverted
  by the restore guard and show in the statistics. BPF-specific
  strategies come later.

## 9. Non-goals

- SSA or structured-control-flow lifting (WasmSSA-style); that is an
  analysis layer above this representation.
- Verifier modelling (abstract states, ranges); the verifier is the
  oracle.
- Maps, BTF, relocations, subprograms, atomics.
- A libFuzzer route for eBPF: in-process coverage feedback cannot
  observe the kernel verifier; the mutation loop is the campaign
  driver.
- Upstreaming to MLIR.

## 10. Open questions

- Whether v0 needs the long-jump opcode (`gotol`); the corpus scan
  decides. The scan waits on a kernel tree with selftests objects.
- The golden field-placement vectors go through the system uapi header
  (`<linux/bpf.h>`, opcode tables and `struct bpf_insn`). The
  alternative — assembling goldens with the in-tree BPF backend — needs
  the BPF target enabled in the linked LLVM build; revisit if the
  system-header dependency bites on a CI image without linux-libc-dev.

## 11. Acceptance (E2–E4)

- E2: lit round-trip on hand-written seeds, including `bpf.lift` and
  `bpf.emit` documents; the structural verifier rejects malformed
  structure; TableGen builds.
- E3: round-trip unit tests pass; golden field-placement vectors match
  the kernel uapi opcode values; lift and emit entry functions build
  and verify their ops; corpus scan report committed with failure
  classes and no crashes.
- E4: running the eBPF mutation pipeline on `mutator-ebpf-opt` mutates
  seeds deterministically, and the mutated module emits to bytes
  without error; lift and emit paths round-trip byte-exactly (exposed
  via flags or `--pass-pipeline` per `../driver/targets.md` §9).
