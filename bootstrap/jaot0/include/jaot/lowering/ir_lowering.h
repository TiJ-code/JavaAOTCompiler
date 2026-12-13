#pragma once

#include "jaot/ir.h"
#include "jaot/diagnostics.h"

namespace JAOT {
    struct Program;

    class IrLowerer {
    public:
        [[nodiscard]] IR::Program lower(
            const Program &program,
            const SourceFile &sourceFile
        ) const;
    };
}
