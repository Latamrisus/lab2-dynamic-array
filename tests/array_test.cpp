#include "Array.h"

#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

class LifetimeTracked {
public:
    explicit LifetimeTracked(int value) : value(value) { ++live_count; }
    LifetimeTracked(const LifetimeTracked& other) : value(other.value) {
        ++live_count;
    }
    LifetimeTracked(LifetimeTracked&& other) noexcept : value(other.value) {
        other.value = -1;
        ++live_count;
    }
    LifetimeTracked& operator=(const LifetimeTracked&) = delete;
    LifetimeTracked& operator=(LifetimeTracked&&) = delete;
    ~LifetimeTracked() { --live_count; }

    int value;
    inline static int live_count = 0;
};

class CopyFallback {
public:
    explicit CopyFallback(int value) : value(value) {}
    CopyFallback(const CopyFallback& other) : value(other.value) {
        ++copy_count;
    }
    CopyFallback(CopyFallback&& other) noexcept(false) : value(other.value) {
        other.value = -1;
        ++move_count;
    }
    CopyFallback& operator=(const CopyFallback&) = delete;
    CopyFallback& operator=(CopyFallback&&) = delete;

    int value;
    inline static int copy_count = 0;
    inline static int move_count = 0;
};

class CopyOnlyNonAssignable {
public:
    explicit CopyOnlyNonAssignable(int value) : value(value) {}
    CopyOnlyNonAssignable(const CopyOnlyNonAssignable& other)
        : value(other.value) {}
    CopyOnlyNonAssignable(CopyOnlyNonAssignable&&) = delete;
    CopyOnlyNonAssignable& operator=(const CopyOnlyNonAssignable&) = delete;
    CopyOnlyNonAssignable& operator=(CopyOnlyNonAssignable&&) = delete;

    int value;
};

class ThrowingCopy {
public:
    explicit ThrowingCopy(int value) : value(value) { ++live_count; }
    ThrowingCopy(const ThrowingCopy& other) : value(other.value) {
        if (copies_before_throw == 0) {
            throw std::runtime_error("copy failed");
        }
        if (copies_before_throw > 0) {
            --copies_before_throw;
        }
        ++live_count;
    }
    ThrowingCopy(ThrowingCopy&& other) noexcept(false) : value(other.value) {
        other.value = -1;
        ++live_count;
    }
    ThrowingCopy& operator=(const ThrowingCopy&) = delete;
    ThrowingCopy& operator=(ThrowingCopy&&) = delete;
    ~ThrowingCopy() { --live_count; }

    int value;
    inline static int live_count = 0;
    inline static int copies_before_throw = -1;
};

class ThrowingAssignment {
public:
    explicit ThrowingAssignment(int value) : value(value) { ++live_count; }
    ThrowingAssignment(const ThrowingAssignment& other) : value(other.value) {
        ++live_count;
    }
    ThrowingAssignment& operator=(const ThrowingAssignment& other) {
        ++assignment_count;
        if (throw_on_assignment) {
            throw std::runtime_error("assignment failed");
        }
        value = other.value;
        return *this;
    }
    ~ThrowingAssignment() { --live_count; }

    int value;
    inline static int live_count = 0;
    inline static int assignment_count = 0;
    inline static bool throw_on_assignment = false;
};

TEST(ArrayConstruction, DefaultAndZeroCapacityArraysCanGrow) {
    Array<int> default_array;
    Array<int> zero_capacity_array(0);

    EXPECT_EQ(default_array.size(), 0);
    EXPECT_EQ(zero_capacity_array.size(), 0);

    EXPECT_EQ(default_array.insert(4), 0);
    EXPECT_EQ(zero_capacity_array.insert(7), 0);
    EXPECT_EQ(default_array[0], 4);
    EXPECT_EQ(zero_capacity_array[0], 7);
}

TEST(ArrayInsertion, AppendAndIndexedInsertReturnInsertedIndex) {
    Array<int> values(5);

    EXPECT_EQ(values.insert(10), 0);
    EXPECT_EQ(values.insert(30), 1);
    EXPECT_EQ(values.insert(1, 20), 1);
    EXPECT_EQ(values.insert(0, 5), 0);

    ASSERT_EQ(values.size(), 4);
    EXPECT_EQ(values[0], 5);
    EXPECT_EQ(values[1], 10);
    EXPECT_EQ(values[2], 20);
    EXPECT_EQ(values[3], 30);
}

TEST(ArrayInsertion, AppendGrowsAndPreservesAllValues) {
    Array<int> values(1);

    for (int value = 1; value <= 32; ++value) {
        EXPECT_EQ(values.insert(value), value - 1);
    }

    ASSERT_EQ(values.size(), 32);
    for (int index = 0; index < values.size(); ++index) {
        EXPECT_EQ(values[index], index + 1);
    }
}

TEST(ArrayInsertion, ElementAliasesRemainValidAcrossInsertions) {
    Array<int> grows_during_append(1);
    grows_during_append.insert(7);

    EXPECT_EQ(grows_during_append.insert(grows_during_append[0]), 1);
    ASSERT_EQ(grows_during_append.size(), 2);
    EXPECT_EQ(grows_during_append[0], 7);
    EXPECT_EQ(grows_during_append[1], 7);

    Array<int> shifts_in_place(5);
    shifts_in_place.insert(1);
    shifts_in_place.insert(2);
    shifts_in_place.insert(3);

    EXPECT_EQ(shifts_in_place.insert(1, shifts_in_place[2]), 1);
    ASSERT_EQ(shifts_in_place.size(), 4);
    EXPECT_EQ(shifts_in_place[0], 1);
    EXPECT_EQ(shifts_in_place[1], 3);
    EXPECT_EQ(shifts_in_place[2], 2);
    EXPECT_EQ(shifts_in_place[3], 3);
}

TEST(ArrayRemoval, RemovesFirstMiddleAndLastElements) {
    Array<int> values(8);
    for (int value = 1; value <= 5; ++value) {
        values.insert(value);
    }

    values.remove(0);
    ASSERT_EQ(values.size(), 4);
    EXPECT_EQ(values[0], 2);
    EXPECT_EQ(values[3], 5);

    values.remove(1);
    ASSERT_EQ(values.size(), 3);
    EXPECT_EQ(values[0], 2);
    EXPECT_EQ(values[1], 4);
    EXPECT_EQ(values[2], 5);

    values.remove(values.size() - 1);
    ASSERT_EQ(values.size(), 2);
    EXPECT_EQ(values[0], 2);
    EXPECT_EQ(values[1], 4);

    values.remove(0);
    values.remove(0);
    EXPECT_EQ(values.size(), 0);
}

TEST(ArraySpecialMembers, CopiesAreIndependentAndSelfAssignmentIsSafe) {
    Array<int> original(3);
    original.insert(11);
    original.insert(22);

    Array<int> copied(original);
    copied[0] = 99;
    EXPECT_EQ(original[0], 11);
    EXPECT_EQ(copied[0], 99);

    Array<int> assigned;
    assigned.insert(-1);
    assigned = original;
    Array<int>& same_object = assigned;
    assigned = same_object;

    ASSERT_EQ(assigned.size(), 2);
    EXPECT_EQ(assigned[0], 11);
    EXPECT_EQ(assigned[1], 22);
    EXPECT_EQ(original[0], 11);
}

TEST(ArraySpecialMembers, MovesTransferValuesAndLeaveSourcesReusable) {
    Array<int> source(2);
    source.insert(3);
    source.insert(6);

    Array<int> moved(std::move(source));
    ASSERT_EQ(moved.size(), 2);
    EXPECT_EQ(moved[0], 3);
    EXPECT_EQ(moved[1], 6);
    EXPECT_EQ(source.size(), 0);
    EXPECT_EQ(source.insert(9), 0);
    EXPECT_EQ(source[0], 9);

    Array<int> move_source(2);
    move_source.insert(12);
    move_source.insert(24);
    Array<int> move_assigned;
    move_assigned.insert(-5);
    move_assigned = std::move(move_source);

    ASSERT_EQ(move_assigned.size(), 2);
    EXPECT_EQ(move_assigned[0], 12);
    EXPECT_EQ(move_assigned[1], 24);
    EXPECT_EQ(move_source.size(), 0);
    EXPECT_EQ(move_source.insert(48), 0);
    EXPECT_EQ(move_source[0], 48);
}

TEST(ArrayElementTypes, SupportsNonDefaultConstructibleNonAssignableValues) {
    ASSERT_EQ(LifetimeTracked::live_count, 0);
    {
        Array<LifetimeTracked> values(1);
        EXPECT_EQ(LifetimeTracked::live_count, 0);

        values.insert(LifetimeTracked(10));
        EXPECT_EQ(LifetimeTracked::live_count, 1);
        values.insert(LifetimeTracked(20));
        EXPECT_EQ(LifetimeTracked::live_count, 2);
        values.insert(1, LifetimeTracked(15));
        EXPECT_EQ(LifetimeTracked::live_count, 3);
        EXPECT_EQ(values[0].value, 10);
        EXPECT_EQ(values[1].value, 15);
        EXPECT_EQ(values[2].value, 20);

        values.remove(0);
        EXPECT_EQ(LifetimeTracked::live_count, values.size());

        Array<LifetimeTracked> copied(values);
        EXPECT_EQ(LifetimeTracked::live_count, values.size() + copied.size());

        Array<LifetimeTracked> assigned;
        assigned = copied;
        EXPECT_EQ(LifetimeTracked::live_count,
                  values.size() + copied.size() + assigned.size());
    }
    EXPECT_EQ(LifetimeTracked::live_count, 0);
}

TEST(ArrayElementTypes, UsesCopyWhenMoveMayThrowDuringGrowth) {
    CopyFallback::copy_count = 0;
    CopyFallback::move_count = 0;

    Array<CopyFallback> values(1);
    CopyFallback first(1);
    CopyFallback second(2);
    values.insert(first);
    const int copies_before_growth = CopyFallback::copy_count;

    values.insert(second);

    EXPECT_GT(CopyFallback::copy_count, copies_before_growth);
    EXPECT_EQ(CopyFallback::move_count, 0);
    ASSERT_EQ(values.size(), 2);
    EXPECT_EQ(values[0].value, 1);
    EXPECT_EQ(values[1].value, 2);
}

TEST(ArrayElementTypes, SupportsCopyOnlyNonAssignableValuesDuringShifts) {
    Array<CopyOnlyNonAssignable> values(1);
    CopyOnlyNonAssignable first(1);
    CopyOnlyNonAssignable second(2);
    CopyOnlyNonAssignable middle(3);

    values.insert(first);
    values.insert(second);
    values.insert(1, middle);

    ASSERT_EQ(values.size(), 3);
    EXPECT_EQ(values[0].value, 1);
    EXPECT_EQ(values[1].value, 3);
    EXPECT_EQ(values[2].value, 2);
    values.remove(1);
    ASSERT_EQ(values.size(), 2);
    EXPECT_EQ(values[0].value, 1);
    EXPECT_EQ(values[1].value, 2);
}

TEST(ArrayStrings, GrowthPreservesLongStrings) {
    Array<std::string> values(1);
    std::vector<std::string> expected;
    for (int i = 0; i < 20; ++i) {
        expected.push_back(std::string(200, static_cast<char>('a' + i))
                           + std::to_string(i));
        EXPECT_EQ(values.insert(expected.back()), i);
        ASSERT_EQ(values.size(), static_cast<int>(expected.size()));
        for (int j = 0; j < values.size(); ++j) {
            EXPECT_EQ(values[j], expected[j]);
        }
    }
}

TEST(ArrayStrings, AliasedInsertWorksWithAndWithoutGrowth) {
    const std::string first(200, 'a');
    const std::string second(200, 'b');
    Array<std::string> values(2);
    values.insert(first);
    values.insert(second);

    values.insert(0, values[1]);  
    ASSERT_EQ(values.size(), 3);
    EXPECT_EQ(values[0], second);
    EXPECT_EQ(values[1], first);
    EXPECT_EQ(values[2], second);

    values.insert(1, values[2]);  
    ASSERT_EQ(values.size(), 4);
    EXPECT_EQ(values[0], second);
    EXPECT_EQ(values[1], second);
    EXPECT_EQ(values[2], first);
    EXPECT_EQ(values[3], second);
}

TEST(ArrayStrings, ShiftsCopiesAndIteratorsPreserveStrings) {
    const std::string a(200, 'a'), b(200, 'b'), c(200, 'c');
    const std::string d(200, 'd'), e(200, 'e');
    Array<std::string> values(8);
    values.insert(b);
    values.insert(d);
    values.insert(0, a);
    values.insert(2, c);
    values.insert(e);
    ASSERT_EQ(values.size(), 5);
    const std::vector<std::string> expected{a, b, c, d, e};
    for (int i = 0; i < values.size(); ++i) {
        EXPECT_EQ(values[i], expected[i]);
    }

    const auto* buffer = &values[0];
    values.remove(0);
    values.remove(1);
    values.remove(values.size() - 1);
    ASSERT_EQ(values.size(), 2);
    EXPECT_EQ(&values[0], buffer);
    EXPECT_EQ(values[0], b);
    EXPECT_EQ(values[1], d);

    Array<std::string> copied(values);
    Array<std::string> assigned;
    assigned.insert(a);
    assigned = values;
    values[0] = e;
    EXPECT_EQ(copied[0], b);
    EXPECT_EQ(assigned[0], b);
    EXPECT_EQ(copied[1], d);
    EXPECT_EQ(assigned[1], d);

    const Array<std::string>& const_values = copied;
    std::vector<std::string> forward, reverse;
    for (auto it = const_values.iterator(); it.hasNext(); it.next()) {
        forward.push_back(it.get());
    }
    for (auto it = const_values.reverseIterator(); it.hasNext(); it.next()) {
        reverse.push_back(it.get());
    }
    EXPECT_EQ(forward, (std::vector<std::string>{b, d}));
    EXPECT_EQ(reverse, (std::vector<std::string>{d, b}));
}

TEST(ArrayExceptions, CopyConstructionGrowthAndAssignmentCleanUpOnFailure) {
    ASSERT_EQ(ThrowingCopy::live_count, 0);
    {
        ThrowingCopy first(1);
        ThrowingCopy second(2);
        Array<ThrowingCopy> values(1);
        values.insert(first);

        ThrowingCopy::copies_before_throw = 1;
        EXPECT_THROW(values.insert(second), std::runtime_error);
        ThrowingCopy::copies_before_throw = -1;
        ASSERT_EQ(values.size(), 1);
        EXPECT_EQ(values[0].value, 1);
        EXPECT_EQ(ThrowingCopy::live_count, 3);

        values.insert(second);
        ASSERT_EQ(values.size(), 2);
        EXPECT_EQ(ThrowingCopy::live_count, 4);

        ThrowingCopy::copies_before_throw = 1;
        EXPECT_THROW(
            {
                Array<ThrowingCopy> failed_copy(values);
                (void)failed_copy;
            },
            std::runtime_error);
        ThrowingCopy::copies_before_throw = -1;
        EXPECT_EQ(ThrowingCopy::live_count, 4);

        ThrowingCopy previous_value(77);
        Array<ThrowingCopy> destination;
        destination.insert(previous_value);
        ThrowingCopy::copies_before_throw = 1;
        EXPECT_THROW(destination = values, std::runtime_error);
        ThrowingCopy::copies_before_throw = -1;

        ASSERT_EQ(destination.size(), 1);
        EXPECT_EQ(destination[0].value, 77);
        EXPECT_EQ(ThrowingCopy::live_count, 6);
    }
    EXPECT_EQ(ThrowingCopy::live_count, 0);
}

TEST(ArrayExceptions, FailedInsertPreservesOriginalArray) {
    const std::vector<std::pair<int, int>> insert_cases{
        {3, 0}, {3, 1}, {3, 3}, {6, 0}, {6, 1}, {6, 3}};
    for (const auto& [capacity, position] : insert_cases) {
        const int last_copy_budget = capacity == 6 && position == 3 ? 1 : 4;
        for (int copy_budget = 0; copy_budget <= last_copy_budget;
             ++copy_budget) {
            SCOPED_TRACE("capacity=" + std::to_string(capacity)
                         + ", position=" + std::to_string(position)
                         + ", copy_budget=" + std::to_string(copy_budget));
            ASSERT_EQ(ThrowingCopy::live_count, 0);
            {
                ThrowingCopy first(1);
                ThrowingCopy second(2);
                ThrowingCopy third(3);
                ThrowingCopy incoming(9);
                Array<ThrowingCopy> values(capacity);
                values.insert(first);
                values.insert(second);
                values.insert(third);

                const int original_live_count = ThrowingCopy::live_count;
                const auto* original_data = &values[0];
                ThrowingCopy::copies_before_throw = copy_budget;
                EXPECT_THROW(values.insert(position, incoming),
                             std::runtime_error);
                ThrowingCopy::copies_before_throw = -1;

                ASSERT_EQ(values.size(), 3);
                EXPECT_EQ(&values[0], original_data);
                EXPECT_EQ(values[0].value, 1);
                EXPECT_EQ(values[1].value, 2);
                EXPECT_EQ(values[2].value, 3);
                EXPECT_EQ(ThrowingCopy::live_count, original_live_count);

                EXPECT_EQ(values.insert(position, incoming), position);
                std::vector<int> expected{1, 2, 3};
                expected.insert(expected.begin() + position, 9);
                ASSERT_EQ(values.size(), expected.size());
                for (int index = 0; index < values.size(); ++index) {
                    EXPECT_EQ(values[index].value, expected[index]);
                }
                EXPECT_EQ(ThrowingCopy::live_count,
                          original_live_count + 1);
            }
            EXPECT_EQ(ThrowingCopy::live_count, 0);
        }
    }

    ASSERT_EQ(ThrowingCopy::live_count, 0);
    {
        ThrowingCopy first(1);
        ThrowingCopy second(2);
        ThrowingCopy third(3);
        Array<ThrowingCopy> values(6);
        values.insert(first);
        values.insert(second);
        values.insert(third);

        const int original_live_count = ThrowingCopy::live_count;
        const auto* original_data = &values[0];
        ThrowingCopy::copies_before_throw = 4;
        EXPECT_THROW(values.insert(0, values[2]), std::runtime_error);
        ThrowingCopy::copies_before_throw = -1;

        ASSERT_EQ(values.size(), 3);
        EXPECT_EQ(&values[0], original_data);
        EXPECT_EQ(values[0].value, 1);
        EXPECT_EQ(values[1].value, 2);
        EXPECT_EQ(values[2].value, 3);
        EXPECT_EQ(ThrowingCopy::live_count, original_live_count);

        EXPECT_EQ(values.insert(0, values[2]), 0);
        ASSERT_EQ(values.size(), 4);
        EXPECT_EQ(values[0].value, 3);
        EXPECT_EQ(values[1].value, 1);
        EXPECT_EQ(values[2].value, 2);
        EXPECT_EQ(values[3].value, 3);
        EXPECT_EQ(ThrowingCopy::live_count, original_live_count + 1);
    }
    EXPECT_EQ(ThrowingCopy::live_count, 0);
}

TEST(ArrayExceptions, FailedRemovePreservesOriginalArray) {
    for (int position = 0; position < 3; ++position) {
        for (int copy_budget = 0; copy_budget <= 1; ++copy_budget) {
            SCOPED_TRACE("position=" + std::to_string(position)
                         + ", copy_budget=" + std::to_string(copy_budget));
            ASSERT_EQ(ThrowingCopy::live_count, 0);
            {
                ThrowingCopy first(1);
                ThrowingCopy second(2);
                ThrowingCopy third(3);
                Array<ThrowingCopy> values(6);
                values.insert(first);
                values.insert(second);
                values.insert(third);

                const int original_live_count = ThrowingCopy::live_count;
                const auto* original_data = &values[0];
                ThrowingCopy::copies_before_throw = copy_budget;
                EXPECT_THROW(values.remove(position), std::runtime_error);
                ThrowingCopy::copies_before_throw = -1;

                ASSERT_EQ(values.size(), 3);
                EXPECT_EQ(&values[0], original_data);
                EXPECT_EQ(values[0].value, 1);
                EXPECT_EQ(values[1].value, 2);
                EXPECT_EQ(values[2].value, 3);
                EXPECT_EQ(ThrowingCopy::live_count, original_live_count);

                values.remove(position);
                const std::vector<int> expected_before_remove{1, 2, 3};
                std::vector<int> expected = expected_before_remove;
                expected.erase(expected.begin() + position);
                ASSERT_EQ(values.size(), expected.size());
                for (int index = 0; index < values.size(); ++index) {
                    EXPECT_EQ(values[index].value, expected[index]);
                }
                EXPECT_EQ(ThrowingCopy::live_count,
                          original_live_count - 1);
            }
            EXPECT_EQ(ThrowingCopy::live_count, 0);
        }
    }
}

TEST(ArrayRemoval, InvalidIndicesThrowOutOfRange) {
    Array<int> empty;
    EXPECT_THROW(empty.remove(0), std::out_of_range);

    Array<int> values(3);
    values.insert(1);
    values.insert(2);
    values.insert(3);
    EXPECT_THROW(values.remove(-1), std::out_of_range);
    EXPECT_THROW(values.remove(values.size()), std::out_of_range);
    ASSERT_EQ(values.size(), 3);
    EXPECT_EQ(values[0], 1);
    EXPECT_EQ(values[1], 2);
    EXPECT_EQ(values[2], 3);
}

TEST(ArrayExceptions, IteratorSetUsesAssignmentAndPreservesSizeOnFailure) {
    ASSERT_EQ(ThrowingAssignment::live_count, 0);
    ThrowingAssignment::assignment_count = 0;
    {
        Array<ThrowingAssignment> values;
        values.insert(ThrowingAssignment(1));
        values.insert(ThrowingAssignment(2));
        values.insert(ThrowingAssignment(3));
        ThrowingAssignment incoming(9);
        auto iterator = values.iterator();
        const auto* original_address = &values[0];

        ThrowingAssignment::throw_on_assignment = true;
        EXPECT_THROW(iterator.set(incoming), std::runtime_error);
        ThrowingAssignment::throw_on_assignment = false;

        EXPECT_EQ(ThrowingAssignment::assignment_count, 1);
        ASSERT_EQ(values.size(), 3);
        EXPECT_EQ(ThrowingAssignment::live_count, 4);
        EXPECT_EQ(&values[0], original_address);
        EXPECT_EQ(values[0].value, 1);
        EXPECT_EQ(values[1].value, 2);
        EXPECT_EQ(values[2].value, 3);

        iterator.set(incoming);
        EXPECT_EQ(ThrowingAssignment::assignment_count, 2);
        EXPECT_EQ(values[0].value, 9);
        EXPECT_EQ(values.size(), 3);
        EXPECT_EQ(ThrowingAssignment::live_count, 4);
    }
    EXPECT_EQ(ThrowingAssignment::live_count, 0);
}

TEST(ArrayIteration, ForwardIteratorVisitsCurrentElementAndCanMutate) {
    Array<int> values(4);
    for (int value = 1; value <= 4; ++value) {
        values.insert(value);
    }

    auto iterator = values.iterator();
    std::vector<int> observed;
    ASSERT_TRUE(iterator.hasNext());
    iterator.set(10);
    while (iterator.hasNext()) {
        observed.push_back(iterator.get());
        iterator.next();
    }

    EXPECT_EQ(observed, (std::vector<int>{10, 2, 3, 4}));
    EXPECT_FALSE(iterator.hasNext());
    EXPECT_EQ(values[0], 10);
}

TEST(ArrayIteration, ReverseIteratorVisitsElementsFromLastToFirst) {
    Array<int> values(4);
    for (int value = 1; value <= 4; ++value) {
        values.insert(value);
    }

    Array<int>::Iterator iterator = values.reverseIterator();
    std::vector<int> observed;
    while (iterator.hasNext()) {
        observed.push_back(iterator.get());
        iterator.next();
    }

    EXPECT_EQ(observed, (std::vector<int>{4, 3, 2, 1}));
    EXPECT_FALSE(iterator.hasNext());
}

TEST(ArrayIteration, ConstIteratorsTraverseWithoutChangingElements) {
    Array<int> mutable_values(3);
    mutable_values.insert(2);
    mutable_values.insert(4);
    mutable_values.insert(6);
    const Array<int>& values = mutable_values;

    std::vector<int> forward;
    for (auto iterator = values.iterator(); iterator.hasNext(); iterator.next()) {
        forward.push_back(iterator.get());
    }
    std::vector<int> reverse;
    Array<int>::ConstIterator reverse_iterator = values.reverseIterator();
    for (; reverse_iterator.hasNext(); reverse_iterator.next()) {
        reverse.push_back(reverse_iterator.get());
    }

    EXPECT_EQ(forward, (std::vector<int>{2, 4, 6}));
    EXPECT_EQ(reverse, (std::vector<int>{6, 4, 2}));
    EXPECT_EQ(mutable_values[0], 2);
    EXPECT_EQ(mutable_values[2], 6);
}

TEST(ArrayIteration, EmptyArrayIteratorsHaveNoCurrentElement) {
    Array<int> values;
    const Array<int>& const_values = values;

    EXPECT_FALSE(values.iterator().hasNext());
    EXPECT_FALSE(values.reverseIterator().hasNext());
    EXPECT_FALSE(const_values.iterator().hasNext());
    EXPECT_FALSE(const_values.reverseIterator().hasNext());
}

}
