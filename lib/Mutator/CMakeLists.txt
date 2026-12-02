add_library(MutatorCore STATIC Mutate.cpp MutationPool.cpp)
target_link_libraries(MutatorCore PUBLIC
  MLIRIR
  MLIRParser
  MLIRRegisterAllDialects
  MLIRSupport
  MutatorSeedDialect
)

add_subdirectory(Fuzzer)
