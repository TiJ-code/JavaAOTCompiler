#include "runtime.h"
#include "../../runtime/runtime.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace {
    struct ObjectLayout {
        std::int32_t value;
        std::uint32_t enabled;
        void *next;
    };
}

int main() {
    auto *first = static_cast<ObjectLayout *>(jaot_allocate(sizeof(ObjectLayout)));
    auto *second = static_cast<ObjectLayout *>(jaot_allocate(sizeof(ObjectLayout)));

    const bool fieldsAreZero =
        first->value == 0 &&
        first->enabled == 0 &&
        first->next == nullptr;

    const bool objectsAreDistinct = first != second;

    auto *array = static_cast<std::int32_t *>(
        jaot_array_allocate(3, sizeof(std::int32_t))
    );

    *static_cast<std::int32_t *>(jaot_array_element(array, 0)) = 10;
    *static_cast<std::int32_t *>(jaot_array_element(array, 1)) = 20;
    *static_cast<std::int32_t *>(jaot_array_element(array, 2)) = 30;

    const bool arrayValuesAreCorrect =
        *static_cast<std::int32_t *>(jaot_array_element(array, 0)) == 10 &&
        *static_cast<std::int32_t *>(jaot_array_element(array, 1)) == 20 &&
        *static_cast<std::int32_t *>(jaot_array_element(array, 2)) == 30;

    const char leftData[] = {'h', 'i'};
    const char rightData[] = {'h', 'i'};
    const char suffixData[] = {'b', 'y', 'e'};

    const JaotString left{2, leftData};
    const JaotString right{2, rightData};
    const JaotString suffix{3, suffixData};

    auto *concatenated = jaot_string_concat(&left, &suffix);

    const bool stringsWork =
        jaot_string_length(&left) == 2 &&
        jaot_string_equals(&left, &right) &&
        !jaot_string_equals(&left, &suffix) &&
        jaot_string_equals(nullptr, nullptr) &&
        !jaot_string_equals(&left, nullptr) &&
        concatenated->length == 5 &&
        std::memcmp(concatenated->data, "hibye", 5) == 0;

    void *emptyFirst = jaot_allocate(0);
    void *emptySecond = jaot_allocate(0);

    const bool emptyObjectsAreDistinct = emptyFirst != emptySecond;

    std::free(first);
    std::free(second);
    std::free(static_cast<void *>(
        static_cast<JaotArray *>(static_cast<void *>(array)) - 1
    ));
    std::free(emptyFirst);
    std::free(emptySecond);
    std::free(const_cast<char *>(concatenated->data));
    std::free(concatenated);

    return fieldsAreZero &&
        objectsAreDistinct &&
        arrayValuesAreCorrect &&
        stringsWork &&
        emptyObjectsAreDistinct
        ? 0
        : 1;
}