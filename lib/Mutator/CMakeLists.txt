add_library(MutatorCore STATIC Mutate.cpp MutationRegistry.cpp)
target_link_libraries(MutatorCore PUBLIC
  MLIRArithDialect
  MLIRIR
  MLIRParser
  MLIRRegisterAllDialects
  MLIRSupport
  MutatorSeedDialect
)

add_subdirectory(FuzzerAdapter)
add_subdirectory(DriverAdapter)
