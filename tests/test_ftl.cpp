#include <gtest/gtest.h>
#include <optional>
#include <stdexcept>
#include "ftl.h"

// Config used in most tests: 8 blocks x 4 pages = 32 pages,
// ratio 0.25 -> 8 spare pages, 24 logical addresses (0-23).

// ---------- Constructor ----------

TEST(FtlTest, ComputesLogicalCapacity) {
    Ftl ftl(8, 4, 0.25);
    EXPECT_EQ(ftl.getLogicalAmount(), 24);
}

TEST(FtlTest, RejectsRatioOutsideZeroToOne) {
    EXPECT_THROW({ Ftl ftl(8, 4, 0.0); }, std::invalid_argument);
    EXPECT_THROW({ Ftl ftl(8, 4, 1.0); }, std::invalid_argument);
    EXPECT_THROW({ Ftl ftl(8, 4, -0.5); }, std::invalid_argument);
    EXPECT_THROW({ Ftl ftl(8, 4, 1.5); }, std::invalid_argument);
}

TEST(FtlTest, RejectsTooLittleSpareSpace) {
    // 3 x 4 = 12 pages, ratio 0.3 -> only 4 spare pages (1 block), need 2 blocks
    EXPECT_THROW({ Ftl ftl(3, 4, 0.3); }, std::invalid_argument);
}

TEST(FtlTest, RejectsTinyFlash) {
    EXPECT_THROW({ Ftl ftl(1, 1, 0.25); }, std::invalid_argument);
}

TEST(FtlTest, RejectsZeroBlocks) {
    // FlashMemory's own constructor should throw first
    EXPECT_THROW({ Ftl ftl(0, 4, 0.5); }, std::invalid_argument);
}

TEST(FtlTest, AcceptsExactlyTwoSpareBlocks) {
    // 4 x 4 = 16 pages, ratio 0.5 -> 8 spare pages = exactly 2 blocks
    Ftl ftl(4, 4, 0.5);
    EXPECT_EQ(ftl.getLogicalAmount(), 8);
}

// ---------- Read ----------

TEST(FtlTest, UnwrittenAddressReadsEmpty) {
    Ftl ftl(8, 4, 0.25);
    EXPECT_FALSE(ftl.read(0).has_value());
    EXPECT_FALSE(ftl.read(23).has_value());
}

TEST(FtlTest, OutOfRangeReadReturnsEmpty) {
    Ftl ftl(8, 4, 0.25);
    EXPECT_FALSE(ftl.read(-1).has_value());
    EXPECT_FALSE(ftl.read(24).has_value());
}

// ---------- Write ----------

TEST(FtlTest, WriteThenRead) {
    Ftl ftl(8, 4, 0.25);
    ASSERT_TRUE(ftl.write(3, 900));

    std::optional<int> result = ftl.read(3);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(*result, 900);
}

TEST(FtlTest, UpdateReturnsNewestValue) {
    Ftl ftl(8, 4, 0.25);
    ASSERT_TRUE(ftl.write(5, 100));
    ASSERT_TRUE(ftl.write(5, 200));
    ASSERT_TRUE(ftl.write(5, 300));

    std::optional<int> result = ftl.read(5);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(*result, 300);
}

TEST(FtlTest, AddressesAreIndependent) {
    Ftl ftl(8, 4, 0.25);
    ASSERT_TRUE(ftl.write(1, 10));
    ASSERT_TRUE(ftl.write(2, 20));
    ASSERT_TRUE(ftl.write(1, 11));   // updating 1 must not touch 2

    EXPECT_EQ(ftl.read(1).value_or(-999), 11);
    EXPECT_EQ(ftl.read(2).value_or(-999), 20);
}

TEST(FtlTest, BoundaryAddressesWork) {
    Ftl ftl(8, 4, 0.25);
    EXPECT_TRUE(ftl.write(0, 1));
    EXPECT_TRUE(ftl.write(23, 2));   // last valid address
    EXPECT_EQ(ftl.read(0).value_or(-999), 1);
    EXPECT_EQ(ftl.read(23).value_or(-999), 2);
}

TEST(FtlTest, OutOfRangeWriteFails) {
    Ftl ftl(8, 4, 0.25);
    EXPECT_FALSE(ftl.write(-1, 5));
    EXPECT_FALSE(ftl.write(24, 5));
}

TEST(FtlTest, StoresNegativeOneAndZeroAsRealData) {
    Ftl ftl(8, 4, 0.25);
    ASSERT_TRUE(ftl.write(0, -1));
    ASSERT_TRUE(ftl.write(1, 0));

    std::optional<int> a = ftl.read(0);
    std::optional<int> b = ftl.read(1);
    ASSERT_TRUE(a.has_value());
    ASSERT_TRUE(b.has_value());
    EXPECT_EQ(*a, -1);
    EXPECT_EQ(*b, 0);
}

// ---------- Running out of space (step 2: no garbage collection yet) ----------
// NOTE: these three describe step-2 behavior. Once garbage collection exists,
// writes should no longer fail when Free pages run out, so update them then.

TEST(FtlTest, WritesSucceedUntilPhysicalSpaceRunsOut) {
    Ftl ftl(4, 4, 0.5);   // 16 physical pages, 8 logical addresses
    for (int i = 0; i < 16; i++) {
        EXPECT_TRUE(ftl.write(i % 8, i)) << "write #" << i << " failed";
    }
    EXPECT_FALSE(ftl.write(0, 99));   // 17th write: no Free pages left
}

TEST(FtlTest, LatestValuesSurviveWhenFull) {
    Ftl ftl(4, 4, 0.5);
    for (int i = 0; i < 16; i++) {
        ASSERT_TRUE(ftl.write(i % 8, i));
    }
    // each address was last written with value (addr + 8)
    for (int addr = 0; addr < 8; addr++) {
        EXPECT_EQ(ftl.read(addr).value_or(-999), addr + 8);
    }
}

TEST(FtlTest, FailedWriteKeepsOldValue) {
    Ftl ftl(4, 4, 0.5);
    for (int i = 0; i < 16; i++) {
        ASSERT_TRUE(ftl.write(i % 8, i));
    }
    ASSERT_FALSE(ftl.write(0, 99));
    EXPECT_EQ(ftl.read(0).value_or(-999), 8);   // still the last successful value
}

TEST(FtlTest, RepeatedUpdatesToOneAddressUseUpSpace) {
    Ftl ftl(4, 4, 0.5);
    for (int i = 0; i < 16; i++) {
        ASSERT_TRUE(ftl.write(0, i));   // each update uses a new page
    }
    EXPECT_FALSE(ftl.write(0, 16));
    EXPECT_EQ(ftl.read(0).value_or(-999), 15);
}