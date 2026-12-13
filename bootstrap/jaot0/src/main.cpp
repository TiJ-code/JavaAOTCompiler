#include "jaot/codegen.h"
#include "jaot/ir_lowering.h"
#include "jaot/lexer.h"
#include "jaot/parser.h"

#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

#include "jaot/ir_validator.h"
#include "jaot/semantic.h"
#include "jaot/diagnostics.h"
#include "jaot/optimizer.h"

namespace {
    void printHelp() {
        std::cout
                << "jaot0 - JAOT stage 0 bootstrap compiler\n"
                << "\n"
                << "usage: jaot0 <input.jaot> [-S] [-o output.s]\n"
                << "\n"
                << "options:\n"
                << "   -S           emit x86-64 assembly\n"
                << "   -o <file>    write output to file\n"
                << "   --help       show this message\n";
    }

    std::string readFile(const std::string &path) {
        std::ifstream input(path);

        if (!input) {
            JAOT::raiseInternalDiagnostic(
                JAOT::DiagnosticPhase::Internal,
                "could not open file " + path
            );
        }

        std::ostringstream contents;
        contents << input.rdbuf();

        return contents.str();
    }
}

int main(int argc, char **argv) {
    try {
        if (argc == 1) {
            printHelp();
            return 0;
        }

        std::string inputPath;
        std::string outputPath;

        bool assembly = false;

        for (int i = 1; i < argc; i++) {
            const std::string arg = argv[i];

            if (arg == "--help") {
                printHelp();
                return 0;
            }

            if (arg == "-S") {
                assembly = true;
                continue;
            }

            if (arg == "-o") {
                if (i + 1 >= argc) {
                    JAOT::raiseInternalDiagnostic(
                        JAOT::DiagnosticPhase::Internal,
                        "-o requires a path"
                    );
                }

                outputPath = argv[++i];
                continue;
            }

            if (!arg.empty() && arg[0] == '-') {
                JAOT::raiseInternalDiagnostic(
                    JAOT::DiagnosticPhase::Internal,
                    "unknown option: " + arg
                );
            }

            if (!inputPath.empty()) {
                JAOT::raiseInternalDiagnostic(
                    JAOT::DiagnosticPhase::Internal,
                    "only one input file is supported"
                );
            }

            inputPath = arg;
        }

        if (inputPath.empty()) {
            JAOT::raiseInternalDiagnostic(
                JAOT::DiagnosticPhase::Internal,
                "no input file"
            );
        }

        if (!assembly) {
            JAOT::raiseInternalDiagnostic(
                JAOT::DiagnosticPhase::Internal,
                "stage 0 currently emits assembly only; use -S"
            );
        }

        JAOT::SourceFile sourceFile{
            .name = inputPath,
            .contents = readFile(inputPath)
        };

        JAOT::Lexer lexer(sourceFile);
        const std::vector<JAOT::Token> tokens = lexer.lex();

        JAOT::Parser parser(tokens, sourceFile);
        const JAOT::Program program = parser.parse();

        JAOT::SematicAnalyzer sematicAnalyzer;
        sematicAnalyzer.analyze(program, sourceFile);

        JAOT::IrLowerer irLowerer;
        JAOT::IR::Program irProgram = irLowerer.lower(program, sourceFile);

        JAOT::Optimizer optimizer;
        optimizer.optimize(irProgram);

        JAOT::IrValidator::validate(irProgram, sourceFile);

        if (outputPath.empty()) {
            outputPath = inputPath + ".s";
        }

        std::ofstream output(outputPath);

        if (!output) {
            JAOT::raiseInternalDiagnostic(
                JAOT::DiagnosticPhase::Internal,
                "could not open file " + outputPath
            );
        }

        JAOT::CodeGenerator generator;
        generator.generate(irProgram, output);

        std::cout
                << "wrote "
                << outputPath
                << "\n";

        return 0;
    } catch (const JAOT::DiagnosticException &error) {
        std::cerr << error.what();
        return 1;
    } catch (const std::exception &error) {
        std::cerr
                << "jaot0: internal compiler error: "
                << error.what()
                << "\n";

        return 1;
    }
}
