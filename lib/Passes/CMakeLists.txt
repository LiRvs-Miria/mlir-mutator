set(LLVM_TARGET_DEFINITIONS ${PROJECT_SOURCE_DIR}/include/Passes/Passes.td)
mlir_tablegen(Passes.h.inc -gen-pass-decls -name Mutator)
add_public_tablegen_target(MutatorPassesIncGen)
target_sources(MutatorCore PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Pipelines.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/MutateBuildPlan.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/MutateExtractResult.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Transform/Pipelines.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Transform/Implement.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Conversion/Bitflip.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Conversion/Pipelines.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Lowering/Bitflip.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Lowering/Pipelines.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Lowering/ArithLawWalk.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Lowering/SameSigSwap.cpp)
target_include_directories(MutatorCore PUBLIC ${CMAKE_CURRENT_BINARY_DIR}/..)
add_dependencies(MutatorCore MutatorPassesIncGen)
