#include "SHMAge.hpp"
#include <cassert>
#include <iostream>
int main(){
 SHMAge age;age.reset(3);
 // new slots must be fully initialized, not reported as three frames old
 assert(age.acquire(1,0)==0);assert(age.acquire(2,1)==0);assert(age.acquire(0,2)==0);
 assert(age.acquire(1,0)==3);
 // Slot 2 stays locked: skip it twice; slot 0 is only 2 frames old.
 assert(age.acquire(0,1)==2);assert(age.acquire(1,0)==2);assert(age.acquire(0,1)==2);
 assert(age.acquire(2,0)==6); // later than the ring length
 // Peek/failed commit rolls rotation back and forces complete redraws.
 assert(age.rollback(2)==0);assert(age.acquire(1,0)==0);assert(age.acquire(2,1)==0);
 age.reset(2);assert(age.acquire(0,1)==0);assert(age.acquire(1,0)==0);assert(age.acquire(0,1)==2);
 age.begin();assert(age.rollback(0)==0);assert(age.acquire(1,0)==0);
 std::cout<<"SHM age tests passed (first use, skipped locked slots, rollback, resize).\n";
}
