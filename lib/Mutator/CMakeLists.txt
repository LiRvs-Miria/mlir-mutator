add_library(MutatorCore STATIC
  MutationRegistry.cpp
  RunMutation.cpp)

target_link_libraries(MutatorCore PUBLIC
  MLIRArithDialect
  MLIRIR
  MLIRParser
  MLIRRegisterAllDialects
  MLIRSupport
  MLIRTransformUtils
  MutatorMutateDialect
  MutatorStrategyDialect
)
