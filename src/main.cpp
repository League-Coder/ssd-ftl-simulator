#include <iostream>
#include "flashmemory.h"
#include <cassert>


int main(){
   FlashMemory test= FlashMemory(8,5);
   assert(test.write(3,4,900));
   assert(test.read(3,4)==900);
   assert(!test.write(3,4,900));
   assert(test.erase(3));
   assert(test.write(3,2,10000));
   assert(!test.write(-1,4,9));
   assert(!test.read(3,999));
   std::cout<<"All test cases passed";

}

