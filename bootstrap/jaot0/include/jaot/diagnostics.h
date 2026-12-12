#pragma once
#include <cstddef>
#include <exception>
#include <ostream>
#include <string>
#include <vector>

namespace JAOT {
    struct SourcePosition {
        std::size_t line = 1;
        std::size_t column = 1;
    };

    struct SourceSpan {
        SourcePosition start;
        SourcePosition end;

        static SourceSpan point(const std::size_t line, const std::size_t column) {
            return {
                .start = {
                    .line = line,
                    .column = column
                },
                .end = {
                    .line = line,
                    .column = column
                }
            };
        }
    };

    struct SourceFile {
        std::string name;
        std::string contents;
    };

    enum class DiagnosticsSeverity {
        Error,
        Warning,
        Note
    };

    enum class DiagnosticPhase {
        Lexing,
        Parsing,
        SemanticAnalysis,
        IRLowering,
        IRValidation,
        CodeGeneration,
        Internal
    };

    struct DiagnosticNote {
        SourceSpan span;
        std::string message;
    };

    struct Diagnostic {
        DiagnosticsSeverity severity;
        DiagnosticPhase phase;
        SourceSpan span;
        std::string message;
        std::string fileName;
        std::string source;
        std::vector<DiagnosticNote> notes;
        std::string help;
    };

    class DiagnosticException final : public std::exception {
    private:
        Diagnostic diagnostic_;
        std::string rendered_;

    public:
        explicit DiagnosticException(Diagnostic diagnostic);

        [[nodiscard]] const char *what() const noexcept override;

        [[nodiscard]] const Diagnostic &diagnostic() const noexcept;
    };

    [[noreturn]] void raiseDiagnostic(Diagnostic diagnostic);
    [[noreturn]] void raiseInternalDiagnostic(
        DiagnosticPhase phase,
        const std::string &message
    );

    void renderDiagnostic(const Diagnostic &diagnostic, std::ostream &out);

    std::string phaseName(DiagnosticPhase phase);
}
