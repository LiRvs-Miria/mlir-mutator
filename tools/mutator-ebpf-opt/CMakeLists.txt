set(LIBS
    MLIROptLib
    MutatorBPFDialect
  )
add_llvm_executable(mutator-ebpf-opt mutator-ebpf-opt.cpp)

llvm_update_compile_flags(mutator-ebpf-opt)
target_link_libraries(mutator-ebpf-opt PRIVATE ${LIBS})

mlir_check_all_link_libraries(mutator-ebpf-opt)
