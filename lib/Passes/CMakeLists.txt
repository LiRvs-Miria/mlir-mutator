set(LLVM_TARGET_DEFINITIONS ${PROJECT_SOURCE_DIR}/include/Passes/Passes.td)
mlir_tablegen(Passes.h.inc -gen-pass-decls -name Mutator)
add_public_tablegen_target(MutatorPassesIncGen)
target_sources(MutatorCore PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Pipelines.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/ArithLaws.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/MutateBuildPlan.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/MutateExtractResult.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Transform/Pipelines.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Transform/Implement.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Conversion/MutateRecipeConvert.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Conversion/StrategyBitflipConvert.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Conversion/ArithLawWalkConvert.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Conversion/SameSigSwapConvert.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Conversion/Pipelines.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Lowering/GetAttribute.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Lowering/ChangeAttribute.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Lowering/MutateExecutePlan.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Lowering/Pipelines.cpp)
target_include_directories(MutatorCore PUBLIC ${CMAKE_CURRENT_BINARY_DIR}/..)
add_dependencies(MutatorCore MutatorPassesIncGen)
