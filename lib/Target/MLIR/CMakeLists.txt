# The MLIR target compiles into MutatorCore, following the shared-engine
# pattern: the target body ships with the shared engine library.
target_sources(MutatorCore PRIVATE Mutate.cpp)

add_library(MutatorMLIRLibFuzzerCustomMutator STATIC
  libFuzzerCustomMutator.cpp)
target_link_libraries(MutatorMLIRLibFuzzerCustomMutator PUBLIC MutatorCore)
