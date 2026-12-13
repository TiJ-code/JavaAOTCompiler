#include "jaot/machine.h"
#include "jaot/runtime_abi.h"

#include <array>
#include <stdexcept>

namespace JAOT {
    namespace {
        constexpr std::array<const char *, 6> ArgumentRegisters = {
            "%rdi", "%rsi", "%rdx", "%rcx", "%r8", "%r9"
        };

        constexpr std::array<const char *, 6> ArgumentRegisters8 = {
            "%dil", "%sil", "%dl", "%cl", "%r8b", "%r9b"
        };

        static constexpr std::array<const char *, 6> ArgumentRegisters16 = {
            "%di", "%si", "%dx", "%cx", "%r8w", "%r9w"
        };

        constexpr std::array<const char *, 6> ArgumentRegisters32 = {
            "%edi", "%esi", "%edx", "%ecx", "%r8d", "%r9d"
        };

        const char *registerName(const ValueLocation value) {
            switch (value.storage) {
                case ValueStorage::Eax:
                    return "%eax";
                case ValueStorage::Ecx:
                    return "%ecx";
                case ValueStorage::Edx:
                    return "%edx";
                case ValueStorage::Rax:
                    return "%rax";
                case ValueStorage::Rcx:
                    return "%rcx";
                case ValueStorage::Rdx:
                    return "%rdx";
                case ValueStorage::Stack:
                    break;
            }

            throw std::runtime_error(
                "stack-resident value has no register name"
            );
        }

        const char *registerName8(const ValueLocation value) {
            switch (value.storage) {
                case ValueStorage::Eax:
                    return "%al";
                case ValueStorage::Ecx:
                    return "%cl";
                case ValueStorage::Edx:
                    return "%dl";
                default:
                    throw std::runtime_error(
                        "byte-sized value has no supported register name");
            }
        }

        const char *registerName16(const ValueLocation value) {
            switch (value.storage) {
                case ValueStorage::Eax:
                    return "%ax";
                case ValueStorage::Ecx:
                    return "%cx";
                case ValueStorage::Edx:
                    return "%dx";
                default:
                    throw std::runtime_error(
                        "short-sized value has no supported register name");
            }
        }

    }

    StringLabel StringPool::intern(std::string_view value) {
        const std::string key(value);

        const auto found = labels_.find(key);
        if (found != labels_.end()) {
            return StringLabel {
                .label = found->second,
                .isNew = false
            };
        }

        const std::string label = ".Ljaot_string_" + std::to_string(nextLabel_++);

        labels_.emplace(key, label);

        return StringLabel {
            .label = label,
            .isNew = true
        };
    }

    Machine::Machine(std::ostream &out, StringPool &stringPool) : out_(out), stringPool_(stringPool) {}

    void Machine::beginFunction(const std::string_view symbol, const int frameSize) {
        out_ << ".text\n";
        out_ << ".globl " << symbol << "\n";
        out_ << ".type " << symbol << ", @function\n";
        out_ << symbol << ":\n";
        out_ << "    pushq %rbp\n";
        out_ << "    movq %rsp, %rbp\n";

        if (frameSize > 0) {
            out_ << "    subq $" << frameSize << ", %rsp\n";
        }

        stackDepth_ = 0;
    }

    void Machine::endFunction() const {
        out_ << "    leave\n";
        out_ << "    ret\n";
    }

    int Machine::stackDepth() const {
        return stackDepth_;
    }

    ValueLocation Machine::emitCharConstant(std::int64_t value) const {
        out_ << "    movl $" << value << ", %eax\n";
        return ValueLocation::charInEax();
    }

    ValueLocation Machine::emitByteConstant(std::int64_t value) const {
        out_ << "    movl $" << value << ", %eax\n";
        return ValueLocation::byteInEax();
    }

    ValueLocation Machine::emitIntConstant(const std::int64_t value) const {
        out_ << "    movl $" << value << ", %eax\n";
        return ValueLocation::intInEax();
    }

    ValueLocation Machine::emitShortConstant(const std::int64_t value) const {
        out_ << "    movl $" << value << ", %eax\n";
        return ValueLocation::shortInEax();
    }

    ValueLocation Machine::emitLongConstant(const std::int64_t value) const {
        out_ << "    movabsq $" << value << ", %rax\n";
        return ValueLocation::longInRax();
    }

    ValueLocation Machine::emitBooleanConstant(const bool value) const {
        return emitIntConstant(value ? 1 : 0);
    }

    ValueLocation Machine::emitNull() const {
        out_ << "    xorq %rax, %rax\n";
        return ValueLocation::referenceInRax();
    }

    ValueLocation Machine::emitStringConstant(const std::string_view value) const {
        const StringLabel stringLabel = stringPool_.intern(value);
        const std::string &base = stringLabel.label;

        if (!stringLabel.isNew) {
            out_ << ".text\n";
            out_ << "    leaq " << base << "(%rip), %rax\n";
            return ValueLocation::referenceInRax();
        }

        out_ << ".section .rodata\n";
        out_ << base << "_data:\n";
        out_ << "    .byte ";

        for (std::size_t i = 0; i < value.size(); ++i) {
            if (i != 0) {
                out_ << ", ";
            }

            out_ << static_cast<unsigned int>(
                static_cast<unsigned char>(value[i])
            );
        }

        if (value.empty()) {
            out_ << "0";
        }

        out_ << "\n";
        out_ << base << ":\n";
        out_ << "    .zero " << runtimeStringLengthOffset() << "\n";
        out_ << "    .quad " << value.size() << "\n";
        out_ << "    .zero " <<
            (runtimeStringDataOffset() - sizeof(std::size_t)) << "\n";
        out_ << "    .quad " << base << "_data\n";
        out_ << ".text\n";
        out_ << "    leaq " << base << "(%rip), %rax\n";

        return ValueLocation::referenceInRax();
    }

    ValueLocation Machine::loadFrameSlot(const int offset, const ValueKind kind) const {
        if (kind == ValueKind::Char8) {
            out_ << "    movzbl " << offset << "(%rbp), %eax\n";
            return ValueLocation::charInEax();
        }
        if (kind == ValueKind::Int8) {
            out_ << "    movsbl " << offset << "(%rbp), %eax\n";
            return ValueLocation::byteInEax();
        }
        if (kind == ValueKind::Int16) {
            out_ << "    movswl " << offset << "(%rbp), %eax\n";
            return ValueLocation::shortInEax();
        }
        if (kind == ValueKind::Reference64 || kind == ValueKind::Int64) {
            out_ << "    movq " << offset << "(%rbp), %rax\n";
            return kind == ValueKind::Reference64
                ? ValueLocation::referenceInRax()
                : ValueLocation::longInRax();
        }

        out_ << "    movl " << offset << "(%rbp), %eax\n";
        return ValueLocation::intInEax();
    }

    void Machine::storeFrameSlot(const int offset, const ValueLocation value) const {
        if (value.storage == ValueStorage::Stack) {
            throw std::runtime_error("cannot store a stack-resident value directly into a frame slot");
        }

        if (value.kind == ValueKind::Char8) {
            out_ << "    movb %al, ";
        } else if (value.kind == ValueKind::Int8) {
            out_ << "    movb %al, ";
        } else if (value.kind == ValueKind::Int16) {
            out_ << "    movw %ax, ";
        } else if (value.kind == ValueKind::Reference64 || value.kind == ValueKind::Int64) {
            out_ << "    movq %rax, ";
        } else {
            out_ << "    movl %eax, ";
        }

        out_ << offset << "(%rbp)\n";
    }

    ValueLocation Machine::loadMemory(ValueLocation address, int offset, ValueKind kind) const {
        if (address.kind != ValueKind::Reference64 || address.storage != ValueStorage::Rax) {
            throw std::runtime_error("memory address must be a reference in %rax");
        }

        if (kind == ValueKind::Char8) {
            out_ << "    movzbl " << offset << "(%rax), %eax\n";
            return ValueLocation::charInEax();
        }
        if (kind == ValueKind::Int8) {
            out_ << "    movsbl " << offset << "(%rax), %eax\n";
            return ValueLocation::byteInEax();
        }
        if (kind == ValueKind::Int16) {
            out_ << "    movswl " << offset << "(%rax), %eax\n";
            return ValueLocation::shortInEax();
        }
        if (kind == ValueKind::Reference64 || kind == ValueKind::Int64) {
            out_ << "    movq " << offset << "(%rax), %rax\n";
            return kind == ValueKind::Reference64
                ? ValueLocation::referenceInRax()
                : ValueLocation::longInRax();
        }

        out_ << "    movl " << offset << "(%rax), %eax\n";
        return ValueLocation::intInEax();
    }

    void Machine::storeMemory(ValueLocation address, int offset, ValueLocation value) const {
        if (address.kind != ValueKind::Reference64 || address.storage != ValueStorage::Rax) {
            throw std::runtime_error("memory address must be a reference in %rax");
        }

        if (value.storage == ValueStorage::Stack) {
            throw std::runtime_error("cannot store a stack-resident value directly into memory");
        }

        if (value.kind == ValueKind::Char8) {
            if (value.storage != ValueStorage::Eax &&
                value.storage != ValueStorage::Ecx &&
                value.storage != ValueStorage::Edx) {
                throw std::runtime_error("char value is not in a supported register");
            }

            out_ << "    movb " << registerName8(value)
                 << ", " << offset << "(%rax)\n";
            return;
        }

        if (value.kind == ValueKind::Int8) {
            if (value.storage != ValueStorage::Eax &&
                value.storage != ValueStorage::Ecx &&
                value.storage != ValueStorage::Edx) {
                throw std::runtime_error("byte value is not in a supported register");
            }
            out_ << "    movb " << registerName8(value)
                 << ", " << offset << "(%rax)\n";
            return;
        }

        if (value.kind == ValueKind::Int16) {
            if (value.storage != ValueStorage::Eax &&
                value.storage != ValueStorage::Ecx &&
                value.storage != ValueStorage::Edx) {
                throw std::runtime_error("short value is not in a supported register");
            }
            out_ << "    movw " << registerName16(value) << ", " << offset << "(%rax)\n";
            return;
        }

        if (value.kind == ValueKind::Reference64 || value.kind == ValueKind::Int64) {
            if (value.storage != ValueStorage::Rax &&
                value.storage != ValueStorage::Rcx &&
                value.storage != ValueStorage::Rdx) {
                throw std::runtime_error("reference value is not in a supported register");
            }

            out_ << "    movq " << registerName(value) << ", " << offset << "(%rax)\n";
            return;
        }

        if (value.storage != ValueStorage::Eax &&
            value.storage != ValueStorage::Ecx &&
            value.storage != ValueStorage::Edx) {
            throw std::runtime_error("integer value is not in a supported register");
        }

        out_ << "    movl " << registerName(value) << ", " << offset << "(%rax)\n";
    }

    ValueLocation Machine::saveForLater(ValueLocation value) const {
        if (value.storage == ValueStorage::Stack) {
            throw std::runtime_error("cannot save a stack-resident value");
        }

        if (value.kind == ValueKind::Reference64) {
            if (value.storage == ValueStorage::Rax) {
                out_ << "    movq %rax, %rdx\n";
            } else if (value.storage == ValueStorage::Rcx) {
                out_ << "    movq %rcx, %rdx\n";
            } else if (value.storage != ValueStorage::Rdx) {
                throw std::runtime_error(
                    "reference value is not in a supported register"
                );
            }

            return ValueLocation::referenceInRdx();
        }

        if (value.kind == ValueKind::Int64) {
            if (value.storage == ValueStorage::Rax) {
                out_ << "    movq %rax, %rcx\n";
            } else if (value.storage == ValueStorage::Rdx) {
                out_ << "    movq %rdx, %rcx\n";
            } else if (value.storage != ValueStorage::Rcx) {
                throw std::runtime_error("long value is not in a supported register");
            }
            return ValueLocation::longInRcx();
        }

        if (value.storage == ValueStorage::Eax) {
            out_ << "    movl %eax, %ecx\n";
        } else if (value.storage == ValueStorage::Edx) {
            out_ << "    movl %edx, %ecx\n";
        } else if (value.storage != ValueStorage::Ecx) {
            throw std::runtime_error(
                "integer value is not in a supported register"
            );
        }

        return value.kind == ValueKind::Char8
            ? ValueLocation::charInEcx()
            : value.kind == ValueKind::Int8
            ? ValueLocation::byteInEcx()
            : value.kind == ValueKind::Int16
            ? ValueLocation::shortInEcx()
            : ValueLocation::intInEcx();
    }

    void Machine::storeArgumentInFrame(std::size_t index, int offset, ValueKind kind) const {
        if (index >= ArgumentRegisters.size()) {
            throw std::runtime_error(
                "JAOT0 functions support at most six parameters"
            );
        }

        if (kind == ValueKind::Char8) {
            out_ << "    movb " << ArgumentRegisters8[index] << ", " << offset << "(%rbp)\n";
            return;
        }
        if (kind == ValueKind::Int8) {
            out_ << "    movb " << ArgumentRegisters8[index] << ", "
                 << offset << "(%rbp)\n";
            return;
        }
        if (kind == ValueKind::Int16) {
            out_ << "    movw " << ArgumentRegisters16[index] << ", "
                 << offset << "(%rbp)\n";
            return;
        }
        if (kind == ValueKind::Reference64 || kind == ValueKind::Int64) {
            out_ << "    movq " << ArgumentRegisters[index] << ", " << offset << "(%rbp)\n";
            return;
        }

        out_ << "    movl " << ArgumentRegisters32[index] << ", " << offset << "(%rbp)\n";
    }

    void Machine::normalizeBoolean() const {
        out_ << "    testl %eax, %eax\n";
        out_ << "    setne %al\n";
        out_ << "    movzbl %al, %eax\n";
    }

    void Machine::push(const ValueLocation value) {
        if (value.storage == ValueStorage::Stack) {
            throw std::runtime_error("cannot push a value that is already stack-resident");
        }

        /*
         * both integer and reference values occupy one 8 byte temporary
         * stack slot. Integer values are intentionally pushed through %rax
         * while technically only the low 32 bits are semantically significant.
         */
        out_ << "    pushq %rax\n";
        stackDepth_ += 8;
    }

    ValueLocation Machine::pop(const ValueKind kind) {
        out_ << "    popq %rax\n";
        stackDepth_ -= 8;

        if (kind == ValueKind::Reference64) {
            return ValueLocation::referenceInRax();
        }

        if (kind == ValueKind::Char8) {
            return ValueLocation::charInEax();
        }

        if (kind == ValueKind::Int8) {
            return ValueLocation::byteInEax();
        }

        if (kind == ValueKind::Int64) {
            return ValueLocation::longInRax();
        }

        if (kind == ValueKind::Int16) {
            return ValueLocation::shortInEax();
        }

        return ValueLocation::intInEax();
    }

    void Machine::call(const std::string_view symbol) const {
        emitCallInstruction(symbol);
    }

    void Machine::prepareArgument(const ValueLocation value, const std::size_t index) const {
        if (index >= ArgumentRegisters.size()) {
            throw std::runtime_error("JAOT0 functions support at most six arguments");
        }

        if (value.storage == ValueStorage::Stack) {
            throw std::runtime_error("cannot prepare a stack-resident value as an argument");
        }

        if (value.kind == ValueKind::Reference64 || value.kind == ValueKind::Int64) {
            if (value.storage != ValueStorage::Rax &&
                value.storage != ValueStorage::Rcx &&
                value.storage != ValueStorage::Rdx) {
                throw std::runtime_error("64-bit argument is not in a supported register");
            }
            out_ << "    movq " << registerName(value) << ", "
                 << ArgumentRegisters[index] << "\n";
        } else if (value.kind == ValueKind::Char8 ||
                   value.kind == ValueKind::Int8) {
            out_ << "    movb " << registerName8(value) << ", "
                 << ArgumentRegisters8[index] << "\n";
        } else if (value.kind == ValueKind::Int16) {
            const char *source = value.storage == ValueStorage::Eax
                ? "%ax"
                : value.storage == ValueStorage::Ecx
                ? "%cx"
                : value.storage == ValueStorage::Edx
                ? "%dx"
                : nullptr;
            if (source == nullptr) {
                throw std::runtime_error("16-bit argument is not in a supported register");
            }
            out_ << "    movw " << source << ", "
                 << ArgumentRegisters16[index] << "\n";
        } else {
            if (value.storage != ValueStorage::Eax &&
                value.storage != ValueStorage::Ecx &&
                value.storage != ValueStorage::Edx) {
                throw std::runtime_error("32-bit argument is not in a supported register");
            }
            out_ << "    movl " << registerName(value) << ", "
                 << ArgumentRegisters32[index] << "\n";
        }
    }

    void Machine::collectArguments(const std::size_t count) {
        if (count > ArgumentRegisters.size()) {
            throw std::runtime_error("JAOT0 functions support at most six arguments");
        }

        for (std::size_t i = count; i > 0; --i) {
            out_ << "    popq " << ArgumentRegisters[i - 1] << "\n";
            stackDepth_ -= 8;
        }
    }

    void Machine::test(const ValueLocation value) const {
        if (value.storage == ValueStorage::Stack) {
            throw std::runtime_error("cannot test a stack-resident value directly");
        }

        if (value.kind == ValueKind::Reference64 || value.kind == ValueKind::Int64) {
            out_ << "    testq %rax, %rax\n";
        } else {
            out_ << "    testl %eax, %eax\n";
        }
    }

    void Machine::jump(const std::string_view label) const {
        out_ << "    jmp " << label << "\n";
    }

    void Machine::jumpIfZero(const ValueLocation value, const std::string_view label) const {
        test(value);

        out_ << "    je " << label << "\n";
    }

    void Machine::jumpIfNotZero(const ValueLocation value, const std::string_view label) const {
        test(value);

        out_ << "    jne " << label << "\n";
    }

    void Machine::label(const std::string_view label) const {
        out_ << label << ":\n";
    }

    void Machine::emitUnaryNot() const {
        out_ << "    xorl $1, %eax\n";
        out_ << "    andl $1, %eax\n";
    }

    void Machine::emitBinaryIntOperation(const std::string_view operation) const {
        if (operation == "+") {
            out_ << "    addl %ecx, %eax\n";
            return;
        }

        if (operation == "-") {
            out_ << "    subl %ecx, %eax\n";
            return;
        }

        if (operation == "*") {
            out_ << "    imull %ecx, %eax\n";
            return;
        }

        throw std::runtime_error(
            "unknown integer binary operation: " + std::string(operation)
        );
    }

    void Machine::emitBinaryOperation(
        const std::string_view operation,
        const ValueKind kind
    ) const {
        if (kind == ValueKind::Int16) {
            emitBinaryIntOperation(operation);
            out_ << "    movswl %ax, %eax\n";
            return;
        }
        if (kind == ValueKind::Int8) {
            emitBinaryIntOperation(operation);
            out_ << "    movsbl %al, %eax\n";
            return;
        }
        if (kind != ValueKind::Int64) {
            emitBinaryIntOperation(operation);
            return;
        }

        if (operation == "+") {
            out_ << "    addq %rcx, %rax\n";
        } else if (operation == "-") {
            out_ << "    subq %rcx, %rax\n";
        } else if (operation == "*") {
            out_ << "    imulq %rcx, %rax\n";
        } else {
            throw std::runtime_error("unknown long binary operation");
        }
    }

    void Machine::emitComparison(const ValueLocation left, const ValueLocation right, const std::string_view operation) const {
        if (left.storage == ValueStorage::Stack || right.storage == ValueStorage::Stack) {
            throw std::runtime_error("comparison operands must be in registers");
        }

        if (left.kind != right.kind) {
            throw std::runtime_error("comparison operands have incompatible value kinds");
        }

        if (left.kind == ValueKind::Reference64) {
            if (right.storage != ValueStorage::Rax &&
                right.storage != ValueStorage::Rcx &&
                right.storage != ValueStorage::Rdx) {
                throw std::runtime_error(
                    "reference comparison operand is not in a supported register"
                );
            }
        } else if (left.kind == ValueKind::Int64 &&
                   right.storage != ValueStorage::Rax &&
                   right.storage != ValueStorage::Rcx &&
                   right.storage != ValueStorage::Rdx) {
            throw std::runtime_error(
                "long comparison operand is not in a supported register"
            );
        } else if (left.kind != ValueKind::Int64 &&
                   right.storage != ValueStorage::Eax &&
                   right.storage != ValueStorage::Ecx &&
                   right.storage != ValueStorage::Edx) {
            throw std::runtime_error(
                "integer comparison operand is not in a supported register"
            );
        }

        const char *condition = nullptr;

        if (operation == "==") {
            condition = "e";
        } else if (operation == "!=") {
            condition = "ne";
        } else if (operation == "<") {
            condition = "l";
        } else if (operation == ">") {
            condition = "g";
        } else if (operation == "<=") {
            condition = "le";
        } else if (operation == ">=") {
            condition = "ge";
        } else {
            throw std::runtime_error(
                "unknown comparison operation: " + std::string(operation)
            );
        }

        out_ << "    cmp"
             << (left.kind == ValueKind::Reference64 ||
                 left.kind == ValueKind::Int64 ? "q " : "l ")
             << registerName(right)
             << ", "
             << (left.kind == ValueKind::Reference64 ||
                 left.kind == ValueKind::Int64 ? "%rax\n" : "%eax\n");

        out_ << "    set" << condition << "  %al\n";
        out_ << "    movzbl %al, %eax\n";
    }

    void Machine::emitStringEquality(
        const ValueLocation left,
        const ValueLocation right,
        const bool negate
    ) const {
        prepareArgument(left, 0);
        prepareArgument(right, 1);
        call("jaot_string_equals");

        if (negate) {
            out_ << "    xorl $1, %eax\n";
        }
    }

    void Machine::emitDivision(const std::string_view methodName, const std::size_t labelId) const {
        emitDivision(methodName, labelId, ValueKind::Int32);
    }

    void Machine::emitDivision(
        const std::string_view methodName,
        const std::size_t labelId,
        const ValueKind kind
    ) const {
        const std::string base = ".Ljaot_" + std::string(methodName) + "_division_" + std::to_string(labelId);

        const std::string normalLabel = base + "_normal";
        const std::string overflowLabel = base + "_overflow";
        const std::string zeroLabel = base + "_zero";
        const std::string doneLabel = base + "_done";

        const bool isLong = kind == ValueKind::Int64;
        const bool isShort = kind == ValueKind::Int16;
        out_ << "    test" << (isLong ? "q" : "l") << " "
             << (isLong ? "%rcx" : "%ecx") << ", "
             << (isLong ? "%rcx" : "%ecx") << "\n";
        out_ << "    je " << zeroLabel << "\n";

        out_ << "    cmp" << (isLong ? "q" : "l") << " $-1, "
             << (isLong ? "%rcx" : "%ecx") << "\n";
        out_ << "    jne " << normalLabel << "\n";

        if (isLong) {
            out_ << "    movabsq $-9223372036854775808, %rdx\n";
            out_ << "    cmpq %rdx, %rax\n";
        } else {
            out_ << "    cmpl $" << (isShort ? "-32768" : "-2147483648")
                 << ", %eax\n";
        }
        out_ << "    je " << overflowLabel << "\n";

        out_ << normalLabel << ":\n";
        if (isLong) {
            out_ << "    cqto\n";
            out_ << "    idivq %rcx\n";
        } else {
            out_ << "    cltd\n";
            out_ << "    idivl %ecx\n";
            if (isShort) {
                out_ << "    movswl %ax, %eax\n";
            }
        }
        out_ << "    jmp " << doneLabel << "\n";

        out_ << overflowLabel << ":\n";
        if (isLong) {
            out_ << "    movabsq $-9223372036854775808, %rax\n";
        } else {
            out_ << "    movl $" << (isShort ? "-32768" : "-2147483648")
                 << ", %eax\n";
        }
        out_ << "    jmp " << doneLabel << "\n";

        out_ << zeroLabel << ":\n";
        out_ << "    ud2\n";

        out_ << doneLabel << ":\n";
    }

    void Machine::emitCallInstruction(const std::string_view symbol) const {
        const bool needsPadding = stackDepth_ % 16 != 0;

        if (needsPadding) {
            out_ << "    subq $8, %rsp\n";
        }

        out_ << "    call " << symbol << "\n";

        if (needsPadding) {
            out_ << "    addq $8, %rsp\n";
        }
    }
}
