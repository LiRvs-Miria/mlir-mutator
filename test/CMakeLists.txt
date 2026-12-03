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
