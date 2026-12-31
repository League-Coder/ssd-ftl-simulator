#pragma once
#include "flashmemory.h"
#include <vector>
#include <optional>
#include <deque>


// Physical location in flash
struct PhysicalAddress{
    int block= -1;
    int page= -1;
};

// Diffrent storage methods
enum class StoragePolicy{Queue, Stack, LeastWorn };

class Ftl{
    public:
        Ftl(int numBlocks, int pagesInBlock, double overProvRatio,
             StoragePolicy policy = StoragePolicy::Queue, int sthreshold = 2); // Simualte real flash with extra space
        bool write(int logicalAdd, int data);
        std::optional<int> read(int logicalAdd) const;
        int getLogicalAmount() const;
        int getEraseCount(int blockNum) const;


        
    private:
        FlashMemory flash;
        int numLogical;
        int activeBlock;
        int nextPage;
        StoragePolicy policy;
        int gcThreshold;
        std::vector<std::optional<PhysicalAddress>> mappingTable;
        std::deque<int> freeBlocks;
        bool valLogAdd(int logicalAdd) const;
        bool isValidLogical(int totalSpace, int pagesInBlock, int numOfLogical, double ratio, int threshold) const;
        std::optional<int> pickVictim() const;
        std::optional<PhysicalAddress> freePageHelper();
        bool garbageCollect();
        std::optional<int> takeFreeBlock(); // For testing diffrent block acces patterns
};
