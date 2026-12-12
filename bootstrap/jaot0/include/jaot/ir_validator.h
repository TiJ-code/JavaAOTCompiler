#pragma once

#include "jaot/ir.h"
#include "jaot/diagnostics.h"

namespace JAOT {
    class IrValidator {
    public:
        static void validate(const IR::Program &program, const SourceFile &sourceFile);
    };
}
