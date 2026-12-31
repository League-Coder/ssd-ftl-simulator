#include "ftl.h"
#include <cmath>
#include <numeric>
#include <stdexcept>
#include <algorithm>
#include <string>

bool Ftl::valLogAdd(int logicalAdd) const{
    if(logicalAdd<0 || logicalAdd >=numLogical){return false;}
    return true;
}

int Ftl::getEraseCount(int blockNum) const{
    return flash.getEraseCount(blockNum);
}

bool Ftl::isValidLogical(int totalSpace, int pagesInBlock, int numOfLogical, double ratio, int gcThreshold) const{
    if(ratio<=0 || ratio >=1){throw std::invalid_argument("Ratio must be in range (0-1) non-inclusive");}

    if ((totalSpace-numOfLogical)/pagesInBlock < gcThreshold){
       throw std::invalid_argument("For a page and block size of that value, ratio must at least be: "+ std::to_string(gcThreshold));
    }

    if(gcThreshold<2){
        throw std::invalid_argument("Threshold must be greater than 2");
    }

    return true;
}

int Ftl::getLogicalAmount() const{
    return numLogical;
}

Ftl::Ftl(int numBlocks, int pagesInBlock, double overProvRatio, StoragePolicy allocpolicy, int sThreshold)
:flash(numBlocks, pagesInBlock), activeBlock(0), nextPage(0), policy(allocpolicy), gcThreshold(sThreshold){
    int totalSpace= numBlocks*pagesInBlock;
    numLogical= totalSpace - std::ceil(totalSpace*overProvRatio);
    if(isValidLogical(totalSpace,pagesInBlock,numLogical, overProvRatio, gcThreshold)){
        mappingTable.resize(numLogical);
        freeBlocks.resize(numBlocks-1);
        std::iota(freeBlocks.begin(),freeBlocks.end(),1);
    }
}

std::optional<int> Ftl::takeFreeBlock(){
    if(freeBlocks.empty()){return std::nullopt;}
    int current =-1;

    switch(policy){
        case StoragePolicy::Queue:
            current= freeBlocks.front();
            freeBlocks.pop_front();
            break;
        case StoragePolicy::Stack:
            current= freeBlocks.back();
            freeBlocks.pop_back();
            break;
        case StoragePolicy::LeastWorn:{
            auto it= std::min_element(freeBlocks.begin(),freeBlocks.end(),
            [this](const int a , const int b){
                return flash.getEraseCount(a) <flash.getEraseCount(b);
            });
            current=*it;
            freeBlocks.erase(it);
            break;
        }
    }
    return current;
}

bool Ftl::garbageCollect(){
    std::optional<PhysicalAddress> add;

    std::optional<int> victim = pickVictim();
    if(!victim){return false;}

    for(int page = 0; page<flash.getPagesPerBlock();page++){
        std::optional<int> newData= flash.read(*victim,page);
        if(newData){
            add=freePageHelper();
            if(!add){return false;}
            int logAdd=flash.getLogAdd(*victim,page);
            if(!flash.write(add->block,add->page,*newData,logAdd)){
                return false;
            }
            mappingTable[logAdd]={add->block,add->page};
        }
    }
    flash.erase(*victim);
    freeBlocks.push_back(*victim); 

    return true;
}

std::optional<int> Ftl::pickVictim() const{
    int victim=-1;
    int mostInvalid=0;
    for(int block= 0; block<flash.getBlockCount(); block++){
        int invalidCount=flash.getInvalidCount(block);
        if(invalidCount>mostInvalid && block!=activeBlock){
            victim=block;
            mostInvalid= invalidCount;
        }
    }

    if (victim>=0){return victim;}

    return std::nullopt;
}

std::optional<PhysicalAddress> Ftl::freePageHelper(){
    PhysicalAddress current= PhysicalAddress{activeBlock,nextPage};

    if(nextPage<flash.getPagesPerBlock()){
        nextPage++;
        return current;
    }
    
    std::optional<int> freeBlock = takeFreeBlock();
    if(!freeBlock){return std::nullopt;}

    activeBlock=*freeBlock;
    nextPage=0;

    current={activeBlock,nextPage};
    nextPage++;
    return current;
}

bool Ftl::write(int logicalAdd, int data){
    if (!valLogAdd(logicalAdd)){return false;}
    std::optional<PhysicalAddress> add;

    if(nextPage>=flash.getPagesPerBlock() && freeBlocks.size()< gcThreshold){
        if(!garbageCollect()){
            throw std::logic_error("Garbage collection failed: no victim or no free space (internal bug)");
        }
    }

    add= freePageHelper();
    if(!add){return false;}


    if (!mappingTable[logicalAdd]){
        if(!flash.write(add->block,add->page,data,logicalAdd)){return false;}
        mappingTable[logicalAdd]= add;
    }

    else{
        if(!flash.write(add->block,add->page,data,logicalAdd)){return false;}

        flash.markInvalid(mappingTable[logicalAdd]->block, mappingTable[logicalAdd]->page);
        mappingTable[logicalAdd]=add;
    }

    return true;
}

std::optional<int> Ftl::read(int logicalAdd) const{
    if (!valLogAdd(logicalAdd)){return std::nullopt;}

    if(!mappingTable[logicalAdd]){return std::nullopt;}
    
    return flash.read(mappingTable[logicalAdd]->block,mappingTable[logicalAdd]->page);
}
