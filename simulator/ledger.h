#pragma once
#include "auth.h"
#include <vector>
#include <map>
#include <set>

// Domain-separated leaf and branch hashes. Duplicate an unpaired last leaf.
inline std::string merkle(std::vector<std::string> leaves) {
    if (leaves.empty()) throw std::invalid_argument("empty tree");
    for (auto& leaf:leaves) leaf=auth::hash("L"+leaf);
    while (leaves.size()>1) {
        if (leaves.size()%2) leaves.push_back(leaves.back());
        for (size_t i=0;i<leaves.size();i+=2)
            leaves[i/2]=auth::hash("B"+leaves[i]+leaves[i+1]);
        leaves.resize(leaves.size()/2);
    }
    return leaves.front();
}

// Permissioned finality: one vote per issuer and parent. Votes may precede
// the proposal. A strict majority is required, including the local check.
struct Ballot {
    using Id=uint8_t;
    std::map<std::pair<Id,std::string>,std::string> locks;
    std::map<std::string,std::set<Id>> votes;
    std::map<std::string,std::string> proposals;
    std::set<std::string> committed;

    bool propose(Id issuer,const std::string& block) {
        auto digest=auth::hash(block);
        if (!locks.emplace(std::make_pair(issuer,block.substr(0,32)),digest).second)
            return false;
        proposals.emplace(digest,block);
        return true;
    }
    bool vote(Id voter,const std::string& digest,int count) {
        if (voter==0 || voter>count || digest.size()!=32 || committed.count(digest)) return false;
        auto& group=votes[digest];
        group.insert(voter);
        if (!proposals.count(digest) || group.size()<=size_t(count/2)) return false;
        committed.insert(digest);
        return true;
    }
};
