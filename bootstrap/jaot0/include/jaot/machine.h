#pragma once

#include <cstddef>
#include <cstdint>
#include <ostream>
#include <string_view>
#include <unordered_map>

namespace JAOT {

    enum class ValueKind {
        Char8,
        Int8,
        Int32,
        Int16,
        Int64,
        Reference64,
    };

    enum class ValueStorage {
        Eax,
        Rax,
        Ecx,
        Rcx,
        Edx,
        Rdx,
        Stack,
    };

    struct ValueLocation {
        ValueKind kind;
        ValueStorage storage;

        static ValueLocation charInEax() {
            return ValueLocation{ .kind = ValueKind::Char8, .storage = ValueStorage::Eax };
        }

        static ValueLocation byteInEax() {
            return ValueLocation{ .kind = ValueKind::Int8, .storage = ValueStorage::Eax };
        }

        static ValueLocation charInEcx() {
            return ValueLocation{ .kind = ValueKind::Char8, .storage = ValueStorage::Ecx };
        }

        static ValueLocation byteInEcx() {
            return ValueLocation{ .kind = ValueKind::Int8, .storage = ValueStorage::Ecx };
        }

        static ValueLocation intInEax() {
            return ValueLocation{ .kind = ValueKind::Int32, .storage = ValueStorage::Eax };
        }

        static ValueLocation shortInEax() {
            return ValueLocation{ .kind = ValueKind::Int16, .storage = ValueStorage::Eax };
        }

        static ValueLocation intInEcx() {
            return ValueLocation{ .kind = ValueKind::Int32, .storage = ValueStorage::Ecx };
        }

        static ValueLocation shortInEcx() {
            return ValueLocation{ .kind = ValueKind::Int16, .storage = ValueStorage::Ecx };
        }

        static ValueLocation intInEdx() {
            return ValueLocation{ .kind = ValueKind::Int32, .storage = ValueStorage::Edx };
        }

        static ValueLocation referenceInRax() {
            return ValueLocation{ .kind = ValueKind::Reference64, .storage = ValueStorage::Rax };
        }

        static ValueLocation referenceInRcx() {
            return ValueLocation{ .kind = ValueKind::Reference64, .storage = ValueStorage::Rcx };
        }

        static ValueLocation referenceInRdx() {
            return ValueLocation{ .kind = ValueKind::Reference64, .storage = ValueStorage::Rdx };
        }

        static ValueLocation longInRax() {
            return ValueLocation{ .kind = ValueKind::Int64, .storage = ValueStorage::Rax };
        }

        static ValueLocation longInRcx() {
            return ValueLocation{ .kind = ValueKind::Int64, .storage = ValueStorage::Rcx };
        }

        static ValueLocation longInRdx() {
            return ValueLocation{ .kind = ValueKind::Int64, .storage = ValueStorage::Rdx };
        }

        static ValueLocation onStack(const ValueKind kind) {
            return ValueLocation{ .kind = kind, .storage = ValueStorage::Stack };
        }

        [[nodiscard]] bool isReference() const {
            return kind == ValueKind::Reference64;
        }
    };

    struct StringLabel {
        std::string label;
        bool isNew;
    };

    class StringPool {
    private:
        std::unordered_map<std::string, std::string> labels_;
        std::size_t nextLabel_ = 0;

    public:
        StringLabel intern(std::string_view value);
    };

    class Machine {
    private:
        void emitCallInstruction(std::string_view symbol) const;

        std::ostream &out_;
        int stackDepth_ = 0;

        StringPool &stringPool_;

    public:
        Machine(std::ostream &out, StringPool &stringPool);

        void beginFunction(std::string_view symbol, int frameSize);

        void endFunction() const;

        int stackDepth() const;

        [[nodiscard]] ValueLocation emitCharConstant(std::int64_t value) const;
        ValueLocation emitByteConstant(std::int64_t value) const;
        ValueLocation emitIntConstant(std::int64_t value) const;
        ValueLocation emitShortConstant(std::int64_t value) const;
        ValueLocation emitLongConstant(std::int64_t value) const;
        ValueLocation emitBooleanConstant(bool value) const;
        ValueLocation emitNull() const;
        ValueLocation emitStringConstant(std::string_view value) const;

        ValueLocation loadFrameSlot(int offset, ValueKind kind) const;

        void storeFrameSlot(int offset, ValueLocation value) const;

        ValueLocation loadMemory(ValueLocation address, int offset, ValueKind kind) const;
        void storeMemory(ValueLocation address, int offset, ValueLocation value) const;

        ValueLocation saveForLater(ValueLocation value) const;

        void storeArgumentInFrame(std::size_t index, int offset, ValueKind kind) const;

        void normalizeBoolean() const;

        void push(ValueLocation value);
        ValueLocation pop(ValueKind kind);

        void call(std::string_view symbol) const;

        void prepareArgument(ValueLocation value, std::size_t index) const;

        void collectArguments(std::size_t count);

        void test(ValueLocation value) const;

        void jump(std::string_view label) const;
        void jumpIfZero(ValueLocation value, std::string_view label) const;
        void jumpIfNotZero(ValueLocation value, std::string_view label) const;

        void label(std::string_view label) const;

        void emitUnaryNot() const;
        void emitBinaryIntOperation(std::string_view operation) const;
        void emitBinaryOperation(std::string_view operation, ValueKind kind) const;

        void emitComparison(ValueLocation left, ValueLocation right, std::string_view operation) const;
        void emitStringEquality(ValueLocation left, ValueLocation right, bool negate) const;

        void emitDivision(std::string_view methodName, std::size_t labelId) const;
        void emitDivision(std::string_view methodName, std::size_t labelId, ValueKind kind) const;

    };
}
