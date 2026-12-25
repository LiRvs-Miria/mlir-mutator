# The MLIR target compiles into MutatorCore, following the Strategies
# pattern: the target body ships with the shared engine library.
target_sources(MutatorCore PRIVATE Mutate.cpp)
