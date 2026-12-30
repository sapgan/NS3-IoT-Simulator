#pragma once
#include "options.h"
#include <cstdint>
#include <map>
#include <set>
#include <vector>

using Id = uint8_t;
using Pair = std::pair<int,int>;

struct Topology {
    int count;
    std::map<Id,Id> parent;
    std::vector<Pair> edges;
    std::set<Pair> expected;
    std::set<Id> gateways;

    Id owner(Id n) const {
        while (n > count) n = parent.at(n);
        return n;
    }
    Topology(const std::string& mode,const Options& opts) {
        if (mode == "private-test-1") {
            count = 6;
            for (int i=1; i<=count; ++i)
                for (int j=i+1; j<=count; ++j) edges.emplace_back(i,j);
            parent = {{7,2},{8,2},{9,2},{10,3},{11,6},{12,6},{13,5},{14,5},{15,4}};
            expected = {{10,7},{11,15}};
        } else if (mode == "network-evolve") {
            count = 2;
            edges = {{1,2}};
            parent = {{3,1},{7,1},{9,2},{4,3},{5,3},{6,3},{8,7},{10,9},{11,9}};
            expected = {{4,6},{10,8}};
        } else if (mode == "puf-test-1") {
            count = 4;
            edges = {{1,2},{1,3},{2,4},{3,4}};
            parent = {{100,3},{101,2},{102,1},{103,1},{104,4},{105,3},{106,4},{107,4}};
            expected = {{100,107},{102,101}};
        } else throw std::invalid_argument("unknown scenario");

        if (opts.lifecycle && (count!=6 || opts.outage || opts.extra))
            throw std::invalid_argument("lifecycle fixture requires original private topology");
        if (opts.outage && (count==4 || opts.extra))
            throw std::invalid_argument("outage fixture requires original private or layered topology");
        int last=parent.rbegin()->first;
        for (int i=1;i<=opts.extra;++i) {
            Id id=last+i;
            parent[id]=count==2 ? Id(i%2 ? 3 : 9) : Id(2+i%(count-1));
            if (i%2==0) expected.emplace(id-1,id);
        }
        for (auto [child,dst]:opts.attachments) {
            const std::set<int> hubs{3,7,9};
            if (!parent.count(child) || opts.lifecycle || opts.outage ||
                (count==2 ? (hubs.count(child) || !hubs.count(dst)) : dst>count || (count==6 && dst==1)))
                throw std::invalid_argument("invalid endpoint attachment");
            parent[child]=dst;
        }
        for (auto [id,p] : parent) edges.emplace_back(id,p);
        for (auto [id,p]:parent) if (p>count) gateways.insert(p);
    }
};
