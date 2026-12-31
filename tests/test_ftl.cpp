#include <gtest/gtest.h>
#include <optional>
#include <random>
#include <vector>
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

// ---------- Garbage collection (step 3) ----------
// These replace the four step-2 "running out of space" tests.

TEST(FtlTest, WritesKeepSucceedingPastPhysicalSize) {
    Ftl ftl(4, 4, 0.5);   // 16 physical pages, 8 logical addresses
    for (int i = 0; i < 200; i++) {   // far more writes than physical pages
        ASSERT_TRUE(ftl.write(i % 8, i)) << "write #" << i << " failed";
    }
}

TEST(FtlTest, LatestValuesSurviveGarbageCollection) {
    Ftl ftl(4, 4, 0.5);
    for (int i = 0; i < 200; i++) {
        ASSERT_TRUE(ftl.write(i % 8, i));
    }
    // last write to address a was the largest i < 200 with i % 8 == a
    for (int addr = 0; addr < 8; addr++) {
        int expected = 192 + addr;
        EXPECT_EQ(ftl.read(addr).value_or(-999), expected) << "address " << addr;
    }
}

TEST(FtlTest, RepeatedUpdatesToOneAddressNeverFail) {
    Ftl ftl(4, 4, 0.5);
    for (int i = 0; i < 500; i++) {
        ASSERT_TRUE(ftl.write(0, i));
    }
    EXPECT_EQ(ftl.read(0).value_or(-999), 499);
}

TEST(FtlTest, ColdDataSurvivesWhileHotDataChurns) {
    // Addresses 0-5 are written once (cold); 6-7 are updated constantly (hot).
    // GC must move the cold pages without losing them.
    Ftl ftl(4, 4, 0.5);
    for (int addr = 0; addr < 6; addr++) {
        ASSERT_TRUE(ftl.write(addr, 1000 + addr));
    }
    for (int i = 0; i < 300; i++) {
        ASSERT_TRUE(ftl.write(6 + (i % 2), i));
    }
    for (int addr = 0; addr < 6; addr++) {
        EXPECT_EQ(ftl.read(addr).value_or(-999), 1000 + addr) << "cold address " << addr;
    }
    EXPECT_EQ(ftl.read(6).value_or(-999), 298);
    EXPECT_EQ(ftl.read(7).value_or(-999), 299);
}

TEST(FtlTest, FullLogicalSpaceThenUpdatesStillWork) {
    Ftl ftl(8, 4, 0.25);   // 24 logical addresses
    for (int addr = 0; addr < 24; addr++) {
        ASSERT_TRUE(ftl.write(addr, addr));      // fill every logical address
    }
    for (int i = 0; i < 1000; i++) {
        ASSERT_TRUE(ftl.write(i % 24, 5000 + i));
    }
    for (int addr = 0; addr < 24; addr++) {
        int last = 5000 + (999 - ((999 - addr) % 24));
        EXPECT_EQ(ftl.read(addr).value_or(-999), last) << "address " << addr;
    }
}

TEST(FtlTest, RandomStressMatchesReferenceModel) {
    // Compare the FTL against a plain array that holds the "right answers".
    Ftl ftl(16, 8, 0.25);
    const int n = ftl.getLogicalAmount();
    std::vector<int> expected(n, -999);           // -999 = never written

    std::mt19937 rng(12345);                      // fixed seed: same run every time
    std::uniform_int_distribution<int> pickAddr(0, n - 1);

    for (int i = 0; i < 100000; i++) {
        int addr = pickAddr(rng);
        ASSERT_TRUE(ftl.write(addr, i)) << "write #" << i << " to " << addr;
        expected[addr] = i;
    }
    for (int addr = 0; addr < n; addr++) {
        if (expected[addr] == -999) {
            EXPECT_FALSE(ftl.read(addr).has_value()) << "address " << addr;
        } else {
            EXPECT_EQ(ftl.read(addr).value_or(-999), expected[addr]) << "address " << addr;
        }
    }
}

TEST(FtlTest, RandomStressWithHotSpot) {
    // 80% of writes go to the first 10% of addresses.
    Ftl ftl(16, 8, 0.25);
    const int n = ftl.getLogicalAmount();
    const int hot = n / 10 > 0 ? n / 10 : 1;
    std::vector<int> expected(n, -999);

    std::mt19937 rng(777);
    std::uniform_int_distribution<int> coin(0, 9);
    std::uniform_int_distribution<int> hotAddr(0, hot - 1);
    std::uniform_int_distribution<int> anyAddr(0, n - 1);

    for (int i = 0; i < 100000; i++) {
        int addr = (coin(rng) < 8) ? hotAddr(rng) : anyAddr(rng);
        ASSERT_TRUE(ftl.write(addr, i)) << "write #" << i;
        expected[addr] = i;
    }
    for (int addr = 0; addr < n; addr++) {
        if (expected[addr] != -999) {
            EXPECT_EQ(ftl.read(addr).value_or(-999), expected[addr]) << "address " << addr;
        }
    }
}

// ---------- Allocation policies (step 4) ----------

// Runs 100,000 random writes and checks every address against a reference
// array. Used by the policy tests below so each policy gets the same workout.
static void runStress(StoragePolicy policy, unsigned seed, bool hotSpot) {
    Ftl ftl(16, 8, 0.25, policy);
    const int n = ftl.getLogicalAmount();
    const int hot = n / 10 > 0 ? n / 10 : 1;
    std::vector<int> expected(n, -999);

    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> anyAddr(0, n - 1);
    std::uniform_int_distribution<int> hotAddr(0, hot - 1);
    std::uniform_int_distribution<int> coin(0, 9);

    for (int i = 0; i < 100000; i++) {
        int addr = (hotSpot && coin(rng) < 8) ? hotAddr(rng) : anyAddr(rng);
        ASSERT_TRUE(ftl.write(addr, i)) << "write #" << i << " to " << addr;
        expected[addr] = i;
    }
    for (int addr = 0; addr < n; addr++) {
        if (expected[addr] == -999) {
            EXPECT_FALSE(ftl.read(addr).has_value()) << "address " << addr;
        } else {
            EXPECT_EQ(ftl.read(addr).value_or(-999), expected[addr]) << "address " << addr;
        }
    }
}

TEST(FtlPolicyTest, ThreeArgumentConstructorStillWorks) {
    Ftl ftl(8, 4, 0.25);   // should default to Queue
    ASSERT_TRUE(ftl.write(0, 42));
    EXPECT_EQ(ftl.read(0).value_or(-999), 42);
}

TEST(FtlPolicyTest, QueueSurvivesUniformStress)     { runStress(StoragePolicy::Queue,     1, false); }
TEST(FtlPolicyTest, StackSurvivesUniformStress)     { runStress(StoragePolicy::Stack,     1, false); }
TEST(FtlPolicyTest, LeastWornSurvivesUniformStress) { runStress(StoragePolicy::LeastWorn, 1, false); }

TEST(FtlPolicyTest, QueueSurvivesHotSpotStress)     { runStress(StoragePolicy::Queue,     2, true); }
TEST(FtlPolicyTest, StackSurvivesHotSpotStress)     { runStress(StoragePolicy::Stack,     2, true); }
TEST(FtlPolicyTest, LeastWornSurvivesHotSpotStress) { runStress(StoragePolicy::LeastWorn, 2, true); }

TEST(FtlPolicyTest, EachPolicyHandlesColdData) {
    for (StoragePolicy p : {StoragePolicy::Queue, StoragePolicy::Stack, StoragePolicy::LeastWorn}) {
        SCOPED_TRACE(static_cast<int>(p));   // shows which policy failed
        Ftl ftl(4, 4, 0.5, p);
        for (int addr = 0; addr < 6; addr++) {
            ASSERT_TRUE(ftl.write(addr, 1000 + addr));
        }
        for (int i = 0; i < 300; i++) {
            ASSERT_TRUE(ftl.write(6 + (i % 2), i));
        }
        for (int addr = 0; addr < 6; addr++) {
            EXPECT_EQ(ftl.read(addr).value_or(-999), 1000 + addr);
        }
    }
}


// Helper: run a uniform random workload and return (max erase - min erase).
static int wearSpread(StoragePolicy policy, int threshold) {
    const int blocks = 32;
    Ftl ftl(blocks, 16, 0.25, policy, threshold);   // 8 spare blocks
    const int n = ftl.getLogicalAmount();
    std::mt19937 rng(1);
    std::uniform_int_distribution<int> anyAddr(0, n - 1);
    for (int i = 0; i < 300000; i++) {
        if (!ftl.write(anyAddr(rng), i)) return -1;   // -1 = a write failed
    }
    int most = 0, least = 1 << 30;
    for (int b = 0; b < blocks; b++) {
        most = std::max(most, ftl.getEraseCount(b));
        least = std::min(least, ftl.getEraseCount(b));
    }
    return most - least;
}

TEST(FtlThresholdTest, RejectsThresholdBelowTwo) {
    EXPECT_THROW({ Ftl ftl(8, 4, 0.25, StoragePolicy::Queue, 1); }, std::invalid_argument);
    EXPECT_THROW({ Ftl ftl(8, 4, 0.25, StoragePolicy::Queue, 0); }, std::invalid_argument);
    EXPECT_THROW({ Ftl ftl(8, 4, 0.25, StoragePolicy::Queue, -3); }, std::invalid_argument);
}

TEST(FtlThresholdTest, RejectsThresholdLargerThanSpareSpace) {
    // 8 x 4 at 0.25 -> 8 spare pages = 2 spare blocks, so threshold 3 is impossible
    EXPECT_THROW({ Ftl ftl(8, 4, 0.25, StoragePolicy::Queue, 3); }, std::invalid_argument);
}

TEST(FtlThresholdTest, AcceptsThresholdEqualToSpareBlocks) {
    // 32 x 16 at 0.25 -> 128 spare pages = 8 spare blocks
    Ftl ftl(32, 16, 0.25, StoragePolicy::Queue, 8);
    ASSERT_TRUE(ftl.write(0, 1));
    EXPECT_EQ(ftl.read(0).value_or(-999), 1);
}

TEST(FtlThresholdTest, HigherThresholdStillCorrectForEveryPolicy) {
    for (StoragePolicy p : {StoragePolicy::Queue, StoragePolicy::Stack, StoragePolicy::LeastWorn}) {
        SCOPED_TRACE(static_cast<int>(p));
        Ftl ftl(32, 16, 0.25, p, 6);
        const int n = ftl.getLogicalAmount();
        std::vector<int> expected(n, -999);
        std::mt19937 rng(99);
        std::uniform_int_distribution<int> anyAddr(0, n - 1);
        for (int i = 0; i < 100000; i++) {
            int addr = anyAddr(rng);
            ASSERT_TRUE(ftl.write(addr, i)) << "write #" << i;
            expected[addr] = i;
        }
        for (int addr = 0; addr < n; addr++) {
            if (expected[addr] != -999) {
                EXPECT_EQ(ftl.read(addr).value_or(-999), expected[addr]) << "address " << addr;
            }
        }
    }
}

TEST(FtlThresholdTest, LeastWornEvensOutWearWhenBlocksAreFree) {
    // With threshold 4, the free list has real choices, so policy matters.
    int leastWorn = wearSpread(StoragePolicy::LeastWorn, 4);
    int stack     = wearSpread(StoragePolicy::Stack, 4);
    int queue     = wearSpread(StoragePolicy::Queue, 4);
    ASSERT_GE(leastWorn, 0) << "a write failed";
    EXPECT_LT(leastWorn, stack);
    EXPECT_LT(leastWorn, queue);
}

TEST(FtlThresholdTest, LeastWornImprovesAsThresholdRises) {
    int atTwo = wearSpread(StoragePolicy::LeastWorn, 2);
    int atSix = wearSpread(StoragePolicy::LeastWorn, 6);
    ASSERT_GE(atTwo, 0);
    ASSERT_GE(atSix, 0);
    EXPECT_LT(atSix, atTwo);
}