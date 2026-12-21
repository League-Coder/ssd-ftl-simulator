#pragma once
#include "flashmemory.h"
#include <vector>
#include <optional>


// Physical location in flash
struct PhysicalAddress{
    int block;
    int page;
};

class Ftl{
    public:
        Ftl(int numBlocks, int pagesInBlock, double overProvRatio); // Simualte real flash with extar space
        bool write(int logicalAdd, int data);
        std::optional<int> read(int logicalAdd) const;
        
    private:
        int numLogical;
        int activeBlock;
        int nextPage;
        FlashMemory flash;
        std::optional<PhysicalAddress> freePageHelper();
        std::vector<std::optional<PhysicalAddress>> mappingTable;
};
