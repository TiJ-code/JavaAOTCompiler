#include "jaot/lowering/ir_lowering.h"
#include "lowering_context.h"
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace JAOT {
    IR::Program IrLowerer::lower(
        const Program &program,
        const SourceFile &sourceFile
    ) const {
        diagnosticSource = &sourceFile;
        MethodReturnTypes returnTypes;
        std::unordered_set<std::string> classNames;
        ClassFields classFields;
        std::size_t methodCount = 0;

        for (const ClassDeclaration &declaration: program.classes) {
            classNames.insert(declaration.name);
            methodCount += declaration.methods.size();

            for (const Method &method: declaration.methods) {
                MethodSignature signature{
                    .name = method.name,
                    .ownerClass = declaration.name,
                    .returnType = method.returnType,
                    .parameterTypes = {}
                };
                for (const Parameter &parameter: method.parameters) {
                    signature.parameterTypes.push_back(parameter.type);
                }
                if (!returnTypes.emplace(
                    declaration.name + "." + method.name,
                    std::move(signature)).second) {
                    loweringError("duplicate method: " + method.name);
                }
            }
        }

        IR::Program result;
        result.classes.reserve(program.classes.size());

        for (const ClassDeclaration &declaration: program.classes) {
            IR::Class irClass;
            irClass.name = declaration.name;
            irClass.fields.reserve(declaration.fields.size());

            std::size_t offset = 0;

            for (const Field &field: declaration.fields) {
                irClass.fields.push_back({
                    .name = field.name,
                    .type = field.type,
                    .offset = offset,
                    .size = field.type.kind == Type::Char ||
                            field.type.kind == Type::Byte
                                ? std::size_t{1}
                                : field.type.kind == Type::Short
                                      ? std::size_t{2}
                                      : field.type.kind == Type::Reference ||
                                        field.type.kind == Type::Array ||
                                        field.type.kind == Type::Long
                                            ? std::size_t{8}
                                            : std::size_t{4}
                });
                offset += irClass.fields.back().size;
            }

            irClass.size = offset;
            classFields.emplace(declaration.name, irClass.fields);
            result.classes.push_back(std::move(irClass));
        }

        result.methods.reserve(methodCount);

        for (const ClassDeclaration &declaration: program.classes) {
            for (const Method &method: declaration.methods) {
                LoweringContext lowerer(
                    returnTypes, classNames, classFields, declaration.name);
                result.methods.push_back(lowerer.lower(method));
            }
        }

        return result;
    }
}
