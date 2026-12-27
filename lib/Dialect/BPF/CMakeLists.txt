add_mlir_dialect_library(MutatorBPFDialect
        BPFDialect.cpp
        BPFCodec.cpp
        BPFOps.cpp

        ADDITIONAL_HEADER_DIRS
        ${MLIRMUTATOR_SOURCE_DIR}/include/Dialect

        DEPENDS
        MLIRBPFOpsIncGen

        LINK_LIBS PUBLIC
        MLIRIR
        )
