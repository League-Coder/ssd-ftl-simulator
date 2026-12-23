#pragma once
#include <vector>
#include <optional>


// Define the possible states for a page
enum class PageState { Free, Valid, Invalid};

// Create page with data as int, due to simplification
struct Page{
    PageState state= PageState::Free;
    int logicalAddress = -1;
    int data= -1;
};

// Create a struct for each block that contain information needed by blocks
struct Block{
    std::vector<Page> pages; // Create vector of pages for flexibilility
    int eraseCount=0;
    int invalidCount=0;
};

class FlashMemory{
    public:
        FlashMemory(int numOfBlocks, int pagesInBlock); //Constructor
        bool erase(int blockNum); // Return success or failure
        bool write(int blockNum, int pageNum, int data, int logicalAddress); // Return success or failure
        std::optional<int> read(int blockNum, int pageNum) const; // Return value if read succesfully and if not return nothing
        bool markInvalid(int blockNum, int pageNum);
        int getBlockCount() const;
        int getLogAdd(int blockNum, int pageNum) const;
        int getInvalidCount(int blockNum) const;
        int getEraseCount(int blockNum) const;
        int getPagesPerBlock() const;
        
    private:
        int blockCount;
        int pagesPerBlock;
        std::vector<Block> blocks;  // Create vector of blocks for flexibilility
        bool isValidAddress (int blockNum) const;
        bool isValidAddress(int blockNum, int pageNum) const;
        
};