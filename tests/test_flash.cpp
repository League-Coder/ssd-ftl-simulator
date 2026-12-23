#include <gtest/gtest.h>
#include <optional>
#include <stdexcept>
#include "flashmemory.h"

// ---------- Constructor ----------

TEST(FlashMemoryTest, ConstructorRejectsZeroBlocks) {
    EXPECT_THROW({ FlashMemory flash(0, 4); }, std::invalid_argument);
}

TEST(FlashMemoryTest, ConstructorRejectsZeroPages) {
    EXPECT_THROW({ FlashMemory flash(4, 0); }, std::invalid_argument);
}

TEST(FlashMemoryTest, ConstructorRejectsNegativeSizes) {
    EXPECT_THROW({ FlashMemory flash(-1, 4); }, std::invalid_argument);
    EXPECT_THROW({ FlashMemory flash(4, -1); }, std::invalid_argument);
}

TEST(FlashMemoryTest, ConstructorReportsSize) {
    FlashMemory flash(4, 8);
    EXPECT_EQ(flash.getBlockCount(), 4);
    EXPECT_EQ(flash.getPagesPerBlock(), 8);
}

TEST(FlashMemoryTest, OneByOneFlashIsAllowed) {
    FlashMemory flash(1, 1);
    EXPECT_TRUE(flash.write(0, 0, 7, 0));
}

// ---------- Read ----------

TEST(FlashMemoryTest, NewPagesReadEmpty) {
    FlashMemory flash(4, 4);
    EXPECT_FALSE(flash.read(0, 0).has_value());
    EXPECT_FALSE(flash.read(3, 3).has_value());   // last page too
}

TEST(FlashMemoryTest, ReadOutOfRangeReturnsEmpty) {
    FlashMemory flash(4, 4);
    EXPECT_FALSE(flash.read(-1, 0).has_value());
    EXPECT_FALSE(flash.read(4, 0).has_value());
    EXPECT_FALSE(flash.read(0, -1).has_value());
    EXPECT_FALSE(flash.read(0, 4).has_value());
}

// ---------- Write ----------

TEST(FlashMemoryTest, WriteThenRead) {
    FlashMemory flash(4, 4);
    EXPECT_TRUE(flash.write(1, 2, 900, 0));

    std::optional<int> result = flash.read(1, 2);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(*result, 900);
}

TEST(FlashMemoryTest, WriteTwiceFails) {
    FlashMemory flash(4, 4);
    EXPECT_TRUE(flash.write(0, 0, 100, 0));
    EXPECT_FALSE(flash.write(0, 0, 200, 0));

    std::optional<int> result = flash.read(0, 0);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(*result, 100);   // failed write must not change the data
}

TEST(FlashMemoryTest, WriteLastPageSucceeds) {
    FlashMemory flash(4, 4);
    EXPECT_TRUE(flash.write(3, 3, 5, 0));   // boundary: last block, last page
}

TEST(FlashMemoryTest, WriteOutOfRangeFails) {
    FlashMemory flash(4, 4);
    EXPECT_FALSE(flash.write(-1, 0, 1, 0));
    EXPECT_FALSE(flash.write(4, 0, 1, 0));
    EXPECT_FALSE(flash.write(0, -1, 1, 0));
    EXPECT_FALSE(flash.write(0, 4, 1, 0));
}

TEST(FlashMemoryTest, StoresNegativeOneAndZeroAsRealData) {
    FlashMemory flash(4, 4);
    ASSERT_TRUE(flash.write(0, 0, -1, 0));
    ASSERT_TRUE(flash.write(0, 1, 0, 0));

    std::optional<int> a = flash.read(0, 0);
    std::optional<int> b = flash.read(0, 1);
    ASSERT_TRUE(a.has_value());
    ASSERT_TRUE(b.has_value());
    EXPECT_EQ(*a, -1);
    EXPECT_EQ(*b, 0);
}

// ---------- Erase ----------

TEST(FlashMemoryTest, EraseResetsAllPagesInBlock) {
    FlashMemory flash(4, 4);
    for (int p = 0; p < 4; p++) {
        ASSERT_TRUE(flash.write(1, p, p * 10, 0));
    }
    EXPECT_TRUE(flash.erase(1));
    for (int p = 0; p < 4; p++) {
        EXPECT_FALSE(flash.read(1, p).has_value());
        EXPECT_TRUE(flash.write(1, p, 99, 0));   // writable again
    }
}

TEST(FlashMemoryTest, EraseDoesNotAffectOtherBlocks) {
    FlashMemory flash(4, 4);
    ASSERT_TRUE(flash.write(0, 0, 11, 0));
    ASSERT_TRUE(flash.write(1, 0, 22, 0));
    ASSERT_TRUE(flash.erase(1));

    std::optional<int> result = flash.read(0, 0);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(*result, 11);
}

TEST(FlashMemoryTest, EraseIncrementsEraseCount) {
    FlashMemory flash(4, 4);
    EXPECT_EQ(flash.getEraseCount(2), 0);
    flash.erase(2);
    EXPECT_EQ(flash.getEraseCount(2), 1);
    flash.erase(2);
    EXPECT_EQ(flash.getEraseCount(2), 2);
    EXPECT_EQ(flash.getEraseCount(0), 0);   // other blocks untouched
}

TEST(FlashMemoryTest, EraseOfEmptyBlockStillCounts) {
    FlashMemory flash(4, 4);
    EXPECT_TRUE(flash.erase(0));             // real hardware erases anyway
    EXPECT_EQ(flash.getEraseCount(0), 1);
}

TEST(FlashMemoryTest, EraseOutOfRangeFails) {
    FlashMemory flash(4, 4);
    EXPECT_FALSE(flash.erase(-1));
    EXPECT_FALSE(flash.erase(4));
}

// ---------- markInvalid ----------

TEST(FlashMemoryTest, MarkInvalidOnValidPageSucceeds) {
    FlashMemory flash(4, 4);
    ASSERT_TRUE(flash.write(0, 0, 5, 0));
    EXPECT_TRUE(flash.markInvalid(0, 0));
    EXPECT_FALSE(flash.read(0, 0).has_value());   // stale data is hidden
}

TEST(FlashMemoryTest, InvalidPageCannotBeWritten) {
    FlashMemory flash(4, 4);
    ASSERT_TRUE(flash.write(0, 0, 5, 0));
    ASSERT_TRUE(flash.markInvalid(0, 0));
    EXPECT_FALSE(flash.write(0, 0, 6, 0));
}

TEST(FlashMemoryTest, MarkInvalidOnFreePageFails) {
    FlashMemory flash(4, 4);
    EXPECT_FALSE(flash.markInvalid(0, 0));
    EXPECT_TRUE(flash.write(0, 0, 1, 0));   // page must still be Free
}

TEST(FlashMemoryTest, MarkInvalidTwiceFails) {
    FlashMemory flash(4, 4);
    ASSERT_TRUE(flash.write(0, 0, 5, 0));
    ASSERT_TRUE(flash.markInvalid(0, 0));
    EXPECT_FALSE(flash.markInvalid(0, 0));
}

TEST(FlashMemoryTest, MarkInvalidOutOfRangeFails) {
    FlashMemory flash(4, 4);
    EXPECT_FALSE(flash.markInvalid(-1, 0));
    EXPECT_FALSE(flash.markInvalid(0, 4));
}

TEST(FlashMemoryTest, EraseMakesInvalidPageWritableAgain) {
    FlashMemory flash(4, 4);
    ASSERT_TRUE(flash.write(2, 1, 5, 0));
    ASSERT_TRUE(flash.markInvalid(2, 1));
    ASSERT_TRUE(flash.erase(2));
    EXPECT_TRUE(flash.write(2, 1, 6, 0));
}

// ---------- Invalid page counter ----------

TEST(FlashMemoryTest, NewBlockHasZeroInvalidPages) {
    FlashMemory flash(4, 4);
    for (int b = 0; b < 4; b++) {
        EXPECT_EQ(flash.getInvalidCount(b), 0);
    }
}

TEST(FlashMemoryTest, MarkInvalidIncrementsCount) {
    FlashMemory flash(4, 4);
    for (int p = 0; p < 3; p++) {
        ASSERT_TRUE(flash.write(1, p, p, 0));
    }
    ASSERT_TRUE(flash.markInvalid(1, 0));
    EXPECT_EQ(flash.getInvalidCount(1), 1);
    ASSERT_TRUE(flash.markInvalid(1, 2));
    EXPECT_EQ(flash.getInvalidCount(1), 2);
}

TEST(FlashMemoryTest, WriteDoesNotChangeInvalidCount) {
    FlashMemory flash(4, 4);
    ASSERT_TRUE(flash.write(0, 0, 5, 0));
    ASSERT_TRUE(flash.write(0, 1, 6, 0));
    EXPECT_EQ(flash.getInvalidCount(0), 0);
}

TEST(FlashMemoryTest, FailedMarkInvalidDoesNotChangeCount) {
    FlashMemory flash(4, 4);
    EXPECT_FALSE(flash.markInvalid(0, 0));        // Free page
    EXPECT_EQ(flash.getInvalidCount(0), 0);

    ASSERT_TRUE(flash.write(0, 1, 5, 0));
    ASSERT_TRUE(flash.markInvalid(0, 1));
    EXPECT_FALSE(flash.markInvalid(0, 1));        // already Invalid
    EXPECT_EQ(flash.getInvalidCount(0), 1);

    EXPECT_FALSE(flash.markInvalid(0, 99));       // out of range
    EXPECT_EQ(flash.getInvalidCount(0), 1);
}

TEST(FlashMemoryTest, InvalidCountIsPerBlock) {
    FlashMemory flash(4, 4);
    ASSERT_TRUE(flash.write(2, 0, 5, 0));
    ASSERT_TRUE(flash.markInvalid(2, 0));
    EXPECT_EQ(flash.getInvalidCount(2), 1);
    EXPECT_EQ(flash.getInvalidCount(1), 0);
    EXPECT_EQ(flash.getInvalidCount(3), 0);
}

TEST(FlashMemoryTest, EraseResetsInvalidCount) {
    FlashMemory flash(4, 4);
    for (int p = 0; p < 4; p++) {
        ASSERT_TRUE(flash.write(1, p, p, 0));
        ASSERT_TRUE(flash.markInvalid(1, p));
    }
    ASSERT_EQ(flash.getInvalidCount(1), 4);
    ASSERT_TRUE(flash.erase(1));
    EXPECT_EQ(flash.getInvalidCount(1), 0);
}

TEST(FlashMemoryTest, InvalidCountStaysCorrectAfterReuse) {
    FlashMemory flash(4, 4);
    // fill, invalidate two, erase, then refill and invalidate one
    for (int p = 0; p < 4; p++) ASSERT_TRUE(flash.write(0, p, p, 0));
    ASSERT_TRUE(flash.markInvalid(0, 0));
    ASSERT_TRUE(flash.markInvalid(0, 3));
    ASSERT_TRUE(flash.erase(0));
    for (int p = 0; p < 4; p++) ASSERT_TRUE(flash.write(0, p, p, 0));
    ASSERT_TRUE(flash.markInvalid(0, 2));
    EXPECT_EQ(flash.getInvalidCount(0), 1);
}

TEST(FlashMemoryTest, InvalidCountMatchesActualPages) {
    // Counter-vs-reality check: after a mix of operations, the counter
    // should equal the number of pages that read as written-but-gone.
    FlashMemory flash(4, 4);
    for (int p = 0; p < 4; p++) ASSERT_TRUE(flash.write(3, p, p, 0));
    ASSERT_TRUE(flash.markInvalid(3, 1));
    ASSERT_TRUE(flash.markInvalid(3, 2));

    int validPages = 0;
    for (int p = 0; p < 4; p++) {
        if (flash.read(3, p).has_value()) validPages++;
    }
    // block is full, so invalid = pages - valid
    EXPECT_EQ(flash.getInvalidCount(3), 4 - validPages);
}