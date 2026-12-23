#include "flashmemory.h"
#include <stdexcept>

FlashMemory::FlashMemory(int numOfBlocks, int pagesInBlock):
    blockCount(numOfBlocks), pagesPerBlock(pagesInBlock){
        if (numOfBlocks<= 0 || pagesInBlock <=0){throw std::invalid_argument("Invalid Input");}
        blocks.resize(numOfBlocks); // Resize vector
        for (int i=0; i<blockCount; i++){ // Resize page amount based on amount given
            blocks[i].pages.resize(pagesPerBlock);
        }
    }

bool FlashMemory::isValidAddress (int blockNum) const{
    if (blockNum<0 || blockNum>=blockCount){return false;}
    return true;
}

bool FlashMemory::isValidAddress(int blockNum, int pageNum) const{
    if (!isValidAddress(blockNum)){return false;}
    if (pageNum<0 || pageNum>=pagesPerBlock){return false;}
    return true;
}

int FlashMemory::getBlockCount() const{
    return blockCount;
}

int FlashMemory::getPagesPerBlock() const{
    return pagesPerBlock;
}

int FlashMemory::getEraseCount(int blockNum) const{
    if (!isValidAddress(blockNum)){return false;}
    return blocks[blockNum].eraseCount;
}

int FlashMemory:: getInvalidCount(int blockNum) const{
    if (!isValidAddress(blockNum)){return false;}
    return blocks[blockNum].invalidCount;
}


bool FlashMemory::erase(int blockNum){
    if (!isValidAddress(blockNum)){return false;} 
    blocks[blockNum].pages.assign(pagesPerBlock,Page{}); // Flash can only erase blocks so clear pages
    blocks[blockNum].eraseCount++; // Increase erase count to keep track of flash wear
    blocks[blockNum].invalidCount=0;
    return true; // Succesful erase
}

bool FlashMemory::write(int blockNum, int pageNum, int data, int logicalAddress){
    if (!isValidAddress(blockNum,pageNum)){return false;}
    Page& currentPage=blocks[blockNum].pages[pageNum];
    if (currentPage.state!=PageState::Free){return false;} //Only write if free
    currentPage.logicalAddress= logicalAddress;
    currentPage.data=data;
    currentPage.state=PageState::Valid;
    return true;
}

std::optional<int> FlashMemory::read(int blockNum, int pageNum) const {
    if (!isValidAddress(blockNum,pageNum)){return std::nullopt;}
    const Page& currentPage=blocks[blockNum].pages[pageNum];
    if(currentPage.state==PageState::Valid){return currentPage.data;}// Valid state is only time read
    return std::nullopt;
}

bool FlashMemory::markInvalid(int blockNum, int pageNum){
    if (!isValidAddress(blockNum,pageNum)){return false;}
    Page& currentPage=blocks[blockNum].pages[pageNum];
    if(currentPage.state!=PageState::Valid){return false;}
    currentPage.state=PageState::Invalid;
    blocks[blockNum].invalidCount++;
    return true;
}

int FlashMemory::getLogAdd(int blockNum, int pageNum) const{
    if (!isValidAddress(blockNum,pageNum)){return false;}
    return blocks[blockNum].pages[pageNum].logicalAddress;
}