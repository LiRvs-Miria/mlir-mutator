set(LLVM_TARGET_DEFINITIONS BPFOps.td)
add_mlir_dialect(BPFOps bpf)
add_mlir_doc(BPFOps BPFOps Dialects/ -gen-dialect-doc -dialect=bpf)
