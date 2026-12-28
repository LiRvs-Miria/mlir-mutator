add_library(MutatorCore STATIC
  MutationDriverMain.cpp
  MutationRegistry.cpp
  RunMutation.cpp)
target_link_libraries(MutatorCore PUBLIC
  LLVMFuzzerCLI
  MLIRArithDialect
  MLIRIR
  MLIRParser
  MLIRRegisterAllDialects
  MLIRSupport
  MutatorMutateDialect
  MutatorStrategyDialect
)
