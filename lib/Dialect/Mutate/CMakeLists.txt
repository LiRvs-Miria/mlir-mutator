add_mlir_dialect_library(MutatorMutateDialect
        MutateTypes.cpp
        MutateDialect.cpp
        MutateOps.cpp

        ADDITIONAL_HEADER_DIRS
        ${MLIRMUTATOR_SOURCE_DIR}/include/Dialect

        DEPENDS
        MLIRMutateOpsIncGen

        LINK_LIBS PUBLIC
        MLIRIR
        )
