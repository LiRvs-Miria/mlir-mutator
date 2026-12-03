# -*- Python -*-

import os

import lit.formats

# name: The name of this test suite.
config.name = "MLIR-MUTATOR-UNIT"

# suffixes: The unit suite discovers gtest binaries, not files.
config.suffixes = []

# test_source_root: The root path where tests are located.
# test_exec_root: The root path where tests should be run.
config.test_source_root = os.path.join(config.mlir_mutator_obj_root, "unittests")
config.test_exec_root = config.test_source_root

# testFormat: The test format to use to interpret tests.
config.test_format = lit.formats.GoogleTest(".", "Tests")

if "TMP" in os.environ:
    config.environment["TMP"] = os.environ["TMP"]
if "TEMP" in os.environ:
    config.environment["TEMP"] = os.environ["TEMP"]
if "HOME" in os.environ:
    config.environment["HOME"] = os.environ["HOME"]

for var in ["ASAN_OPTIONS", "ASAN_SYMBOLIZER_PATH", "UBSAN_OPTIONS", "UBSAN_SYMBOLIZER_PATH"]:
    if var in os.environ:
        config.environment[var] = os.environ[var]
