#pragma once
#include "ir.h"

namespace JAOT {
    class Optimizer {
    private:
        void optimizeMethod(IR::Method &method) const;
        void foldExpressions(IR::Method &method) const;
        void eliminateDeadBlocks(IR::Method &method) const;
        void simplifyControlFlow(IR::Method &method) const;

    public:
        void optimize(IR::Program &program) const;
    };
}
