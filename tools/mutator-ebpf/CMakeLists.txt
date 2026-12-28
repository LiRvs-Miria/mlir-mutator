set(LIBS
    MLIROptLib
    MutatorBPFDialect
  )
add_llvm_executable(mutator-ebpf mutator-ebpf.cpp)

llvm_update_compile_flags(mutator-ebpf)
target_link_libraries(mutator-ebpf PRIVATE ${LIBS})

mlir_check_all_link_libraries(mutator-ebpf)
