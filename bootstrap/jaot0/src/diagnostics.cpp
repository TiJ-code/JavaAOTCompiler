#include "jaot/diagnostics.h"

#include <sstream>

namespace JAOT {
    namespace {
        const char *severityName(const DiagnosticsSeverity severity) {
            switch (severity) {
                case DiagnosticsSeverity::Error:
                    return "error";
                case DiagnosticsSeverity::Warning:
                    return "warning";
                case DiagnosticsSeverity::Note:
                    return "note";
            }

            return "diagnostic";
        }

        std::string sourceLine(const std::string &source, const std::size_t line) {
            std::size_t currentLine = 1;
            std::size_t begin = 0;

            while (currentLine < line && begin < source.size()) {
                const std::size_t newline = source.find('\n', begin);

                if (newline == std::string::npos) {
                    return {};
                }

                begin = newline + 1;
                ++currentLine;
            }

            const std::size_t end = source.find('\n', begin);
            return source.substr(
                begin,
                end == std::string::npos
                    ? std::string::npos
                    : end - begin
            );
        }

        std::string underline(const SourceSpan &span, const std::string &line) {
            const std::size_t start = std::min(span.start.column - 1, line.size());

            std::size_t width = 1;
            if (span.start.line == span.end.line && span.end.column > span.start.column) {
                width = span.end.column - span.start.column;
            }

            if (start + width > line.size()) {
                width = std::max<std::size_t>(1, line.size() - start);
            }

            return std::string(start, ' ') + std::string(std::max<std::size_t>(1, width), '^');
        }
    }

    std::string phaseName(const DiagnosticPhase phase) {
        switch (phase) {
            case DiagnosticPhase::Lexing:
                return "lexing";
            case DiagnosticPhase::Parsing:
                return "parsing";
            case DiagnosticPhase::SemanticAnalysis:
                return "semantic analysis";
            case DiagnosticPhase::IRLowering:
                return "IR lowering";
            case DiagnosticPhase::IRValidation:
                return "IR validation";
            case DiagnosticPhase::CodeGeneration:
                return "code generation";
            case DiagnosticPhase::Internal:
                return "internal";
        }

        return "compiler";
    }

    DiagnosticException::DiagnosticException(Diagnostic diagnostic)
        : diagnostic_(std::move(diagnostic)) {
        std::ostringstream rendered;
        renderDiagnostic(diagnostic_, rendered);
        rendered_ = rendered.str();
    }

    const char *DiagnosticException::what() const noexcept {
        return rendered_.c_str();
    }

    const Diagnostic &DiagnosticException::diagnostic() const noexcept {
        return diagnostic_;
    }

    [[noreturn]] void raiseDiagnostic(Diagnostic diagnostic) {
        throw DiagnosticException(std::move(diagnostic));
    }

    [[noreturn]] void raiseInternalDiagnostic(
        const DiagnosticPhase phase,
        const std::string &message
    ) {
        raiseDiagnostic({
            .severity = DiagnosticsSeverity::Error,
            .phase = phase,
            .span = SourceSpan::point(1, 1),
            .message = message,
            .fileName = "<compiler>",
            .source = "",
            .notes = {},
            .help = "This indicates a compiler bug; please report it."
        });
    }

    void renderDiagnostic(const Diagnostic &diagnostic, std::ostream &out) {
        out << diagnostic.fileName << ':';
        out << diagnostic.span.start.line << ':';
        out << diagnostic.span.start.column << ": ";
        out << severityName(diagnostic.severity) << ": ";
        out << diagnostic.message << '\n';

        const std::string line = sourceLine(diagnostic.source, diagnostic.span.start.line);

        if (!line.empty()) {
            out << "  " << diagnostic.span.start.line;
            out << " | " << line << '\n';
            out << "    | " << underline(diagnostic.span, line) << '\n';
        }

        for (const DiagnosticNote &note: diagnostic.notes) {
            out << "    = note: " << note.message << '\n';
        }

        if (!diagnostic.help.empty()) {
            out << "    = help: " << diagnostic.help << '\n';
        }
    }
}
