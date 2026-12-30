#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

// Normal operation on each issuer's chain. No term/view changes.
struct Consensus {
    using Id=uint8_t;
    struct Decision { bool finalize=false; char broadcast=0; };
    std::map<std::string,std::set<Id>> prepares,commits;
    std::set<std::string> prepared,announced;

    Decision step(const std::string& mode, int n, Id self, Id issuer, Id sender,
                  char phase, const std::string& digest, bool installed) {
        if (sender==0 || sender>n || digest.size()!=32) return {};
        auto& p=prepares[digest];
        auto& c=commits[digest];
        if (phase=='Y') p.insert(sender);
        if (phase=='Z') c.insert(sender);
        if (!installed) return {};
        if (mode=="poa") return {true,0};
        if (mode=="raft") {
            if (self!=issuer) return {c.count(issuer)>0,0};
            if (p.size()>size_t(n/2) && announced.insert(digest).second) return {true,'Z'};
            return {};
        }
        if (mode=="pbft") {
            const size_t threshold=2*n/3+1;
            if (p.size()<threshold) return {};
            bool first=prepared.insert(digest).second;
            c.insert(self);
            return {c.size()>=threshold,first?'Z':char(0)};
        }
        return {p.size()>size_t(n/2),0};
    }
};
