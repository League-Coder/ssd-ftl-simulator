#include "ftl.h"
#include <cmath>
#include <stdexcept>
#include <string>

bool Ftl::valLogAdd(int logicalAdd) const{
    if(logicalAdd<0 || logicalAdd >=numLogical){return false;}
    return true;
}

bool Ftl::isValidLogical(int totalSpace, int pagesInBlock, int numOfLogical, double ratio) const{
    if(ratio<=0 || ratio >=1){throw std::invalid_argument("Ratio must be in range (0-1) non-inclusive");}

    if ((totalSpace-numOfLogical)/pagesInBlock <2){
       throw std::invalid_argument("For a page and block size of that value, ratio must at least be: "+ std::to_string(2.0/(totalSpace/pagesInBlock)));
    }
    return true;
}

int Ftl::getLogicalAmount() const{
    return numLogical;
}

Ftl::Ftl(int numBlocks, int pagesInBlock, double overProvRatio)
:flash(numBlocks, pagesInBlock), activeBlock(0), nextPage(0){
    int totalSpace= numBlocks*pagesInBlock;
    numLogical= totalSpace - std::ceil(totalSpace*overProvRatio);
    if(isValidLogical(totalSpace,pagesInBlock,numLogical, overProvRatio)){
        mappingTable.resize(numLogical);
    }
}

std::optional<PhysicalAddress> Ftl::freePageHelper(){
    if(nextPage<flash.getPagesPerBlock()){
        PhysicalAddress current= PhysicalAddress{activeBlock,nextPage};
        nextPage++;
        return current;
    }

    if(activeBlock+1<flash.getBlockCount()){
        activeBlock++;
        nextPage=0;
        PhysicalAddress current= PhysicalAddress{activeBlock,nextPage};
        nextPage++;
        return current;
    }

    return std::nullopt;
}

bool Ftl::write(int logicalAdd, int data){
    if (!valLogAdd(logicalAdd)){return false;}
    std::optional<PhysicalAddress> add= freePageHelper();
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
