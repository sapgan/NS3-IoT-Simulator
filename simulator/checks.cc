#include "payload.h"
#include "ledger.h"
#include <iostream>

int main() {
    using namespace auth;
    string key(32,0);
    auto sealed=payload(key,"temperature");
    require(payload(key,sealed,true)=="temperature");
    sealed.back()^=1;
    bool rejected=false;
    try { payload(key,sealed,true); } catch (const std::runtime_error&) { rejected=true; }
    require(rejected);
    require(merkle({"a","b","c"})==hash("B"+hash("B"+hash("La")+hash("Lb"))+
                                                hash("B"+hash("Lc")+hash("Lc"))));
    Ballot b;
    string parent(32,0),block=parent+"first",digest=hash(block);
    require(!b.vote(1,digest,4));
    require(b.propose(1,block));
    require(!b.propose(1,block));
    require(!b.propose(1,parent+"fork"));
    require(!b.vote(1,digest,4));
    require(!b.vote(5,digest,4));
    require(!b.vote(2,digest,4));
    require(b.vote(3,digest,4));
    require(!b.vote(4,digest,4));
    std::cout<<"payload, fork, quorum and duplicate checks passed\n";
}
