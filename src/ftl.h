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

class Ftl{
    public:
        Ftl(int numBlocks, int pagesInBlock, double overProvRatio); // Simualte real flash with extar space
        bool write(int logicalAdd, int data);
        std::optional<int> read(int logicalAdd) const;
        int getLogicalAmount() const;

        
    private:
        int numLogical;
        int activeBlock;
        int nextPage;
        FlashMemory flash;
        std::vector<std::optional<PhysicalAddress>> mappingTable;
        std::deque<int> freeBlocks;
        bool valLogAdd(int logicalAdd) const;
        bool isValidLogical(int totalSpace, int pagesInBlock, int numOfLogical, double ratio) const;
        std::optional<int> pickVictim();
        std::optional<PhysicalAddress> freePageHelper();
        bool garbageCollect();
        std::optional<int> takeFreeBlock(); // For testing diffrent block acces patterns
};
