set(LIBS
    LLVMFuzzerCLI
    MLIRArithDialect
    MLIRFuncDialect
    MLIRRegisterAllDialects
    MLIRRegisterAllPasses
    MutatorDriver
    MutatorMLIRLibFuzzerCustomMutator
    MutatorMutateDialect
    MutatorStrategyDialect
  )
add_llvm_executable(mutator-mlir-fuzz mutator-mlir-fuzz.cpp)

llvm_update_compile_flags(mutator-mlir-fuzz)
target_link_libraries(mutator-mlir-fuzz PRIVATE ${LIBS})

mlir_check_all_link_libraries(mutator-mlir-fuzz)
