add_mlir_dialect_library(MutatorStrategyDialect
        StrategyDialect.cpp
        StrategyOps.cpp
        StrategyTypes.cpp

        ADDITIONAL_HEADER_DIRS
        ${MLIRMUTATOR_SOURCE_DIR}/include/Dialect

        DEPENDS
        MLIRStrategyOpsIncGen

        LINK_LIBS PUBLIC
        MLIRIR
        MutatorMutateDialect
        )
