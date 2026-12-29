# Passed to lit.site.cfg.py.in to set up the path where to find libraries.
set(MLIRMUTATOR_TOOLS_DIR ${LLVM_RUNTIME_OUTPUT_INTDIR})
set(MLIRMUTATOR_LIB_DIR ${LLVM_LIBRARY_OUTPUT_INTDIR})

# Whether mutation pass statistics exist in this build. Mirrors the rule in
# llvm/ADT/Statistic.h: stats compile in when assertions are on or the linked
# LLVM build forces them (baked into its generated llvm-config.h).
set(MLIRMUTATOR_LLVM_FORCE_ENABLE_STATS 0)
if(EXISTS "${MLIR_BUILD_DIR}/include/llvm/Config/llvm-config.h")
  file(READ "${MLIR_BUILD_DIR}/include/llvm/Config/llvm-config.h" llvm_config_h)
  if(llvm_config_h MATCHES "#define LLVM_FORCE_ENABLE_STATS 1")
    set(MLIRMUTATOR_LLVM_FORCE_ENABLE_STATS 1)
  endif()
endif()
if(LLVM_ENABLE_ASSERTIONS OR MLIRMUTATOR_LLVM_FORCE_ENABLE_STATS)
  set(MLIRMUTATOR_HAVE_STATS 1)
else()
  set(MLIRMUTATOR_HAVE_STATS 0)
endif()

configure_lit_site_cfg(
  ${CMAKE_CURRENT_SOURCE_DIR}/lit.site.cfg.py.in
  ${CMAKE_CURRENT_BINARY_DIR}/lit.site.cfg.py
  MAIN_CONFIG
  ${CMAKE_CURRENT_SOURCE_DIR}/lit.cfg.py
  PATHS
  "LLVM_SOURCE_DIR"
  "LLVM_TOOLS_DIR"
  "MLIRMUTATOR_BINARY_DIR"
  "MLIRMUTATOR_SOURCE_DIR"
  "MLIRMUTATOR_TOOLS_DIR"
  "MLIRMUTATOR_LIB_DIR"
  )

set(MLIRMUTATOR_TEST_DEPENDS
  FileCheck
  mutator-ebpf-opt
  mutator-mlir-opt
  mutator-mlir-fuzzer
  not
  )

# This target can be used to just build the dependencies
# for the check-mlir-mutator target without executing the tests.
# This is useful for bots when splitting the build step
# from the testing step.
add_custom_target(check-mlir-mutator-build-only
  DEPENDS ${MLIRMUTATOR_TEST_DEPENDS}
  )
set_target_properties(check-mlir-mutator-build-only PROPERTIES FOLDER "Tests")

add_lit_testsuite(check-mlir-mutator "Running the mlir-mutator regression tests"
  ${CMAKE_CURRENT_BINARY_DIR}
  DEPENDS ${MLIRMUTATOR_TEST_DEPENDS}
  )

configure_lit_site_cfg(
  ${CMAKE_CURRENT_SOURCE_DIR}/Unit/lit.site.cfg.py.in
  ${CMAKE_CURRENT_BINARY_DIR}/Unit/lit.site.cfg.py
  MAIN_CONFIG
  ${CMAKE_CURRENT_SOURCE_DIR}/Unit/lit.cfg.py
  PATHS
  "MLIRMUTATOR_BINARY_DIR"
  "MLIRMUTATOR_SOURCE_DIR"
  )

add_lit_testsuite(check-mlir-mutator-unit "Running the mlir-mutator unit tests"
  ${CMAKE_CURRENT_BINARY_DIR}/Unit
  DEPENDS MutatorTests
  )

add_dependencies(check-mlir-mutator check-mlir-mutator-unit)
