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
add_llvm_executable(mutator-mlir-opt mutator-mlir-opt.cpp)

llvm_update_compile_flags(mutator-mlir-opt)
target_link_libraries(mutator-mlir-opt PRIVATE ${LIBS})

mlir_check_all_link_libraries(mutator-mlir-opt)
