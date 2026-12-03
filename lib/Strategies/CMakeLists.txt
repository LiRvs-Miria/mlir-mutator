set(LLVM_TARGET_DEFINITIONS ${PROJECT_SOURCE_DIR}/include/Strategies/Passes.td)
mlir_tablegen(Passes.h.inc -gen-pass-decls -name Mutator)
add_public_tablegen_target(MutatorPassesIncGen)
target_sources(MutatorCore PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Bitflip.cpp
                                   ${CMAKE_CURRENT_SOURCE_DIR}/BitflipUtils.cpp
                                   ${CMAKE_CURRENT_SOURCE_DIR}/Pipelines.cpp
                                   ${CMAKE_CURRENT_SOURCE_DIR}/SameSigSwap.cpp)
target_include_directories(MutatorCore PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/..)
add_dependencies(MutatorCore MutatorPassesIncGen)
