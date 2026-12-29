set(LIBS
    LLVMFuzzerCLI
    MLIRArithDialect
    MLIRFuncDialect
    MLIROptLib
    MLIRRegisterAllDialects
    MLIRRegisterAllPasses
    MutatorCore
    MutatorDriver
    MutatorMutateDialect
    MutatorStrategyDialect
  )
add_llvm_executable(mutator-mlir mutator-mlir.cpp)

llvm_update_compile_flags(mutator-mlir)
target_link_libraries(mutator-mlir PRIVATE ${LIBS})

mlir_check_all_link_libraries(mutator-mlir)
