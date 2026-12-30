#include "experiment.h"

void Experiment::enroll(Id id, Id member, const string& key) {
    auto& s = nodes.at(id);
    s.validator().queue.emplace(member,key);
    std::cout<<"enroll "<<+member<<" "<<+id<<"\n";
    if (s.validator().queue.size()==1) mine(id);
}

void Experiment::mine(Id issuer) {
    int delay=options.blockMs;
    if (options.meanMs)
        delay=std::geometric_distribution<int>(1.0/(options.meanMs+1))(mining);
    metrics.miningMs+=delay;
    Simulator::Schedule(MilliSeconds(delay),&Experiment::publish,this,issuer);
}

void Experiment::publish(Id id) {
    auto& s=nodes.at(id);
    auto [member,key]=s.validator().queue.front();
    metrics.proposal[member]=Metrics::now();
    auto leaves=s.validator().history[id];
    leaves.push_back(char(member)+key);
    string block=s.heads.emplace(id,string(32,0)).first->second + char(member) + key + merkle(leaves);
    for (int v=1; v<=count; ++v) if (v!=id) send(id,v,'B',member,block);
    propose(id,id,block);
}

void Experiment::propose(Id v, Id issuer, const string& block) {
    auto& s=nodes.at(v);
    Id member=block.at(32);
    auto previous=block.substr(0,32);
    if (s.validator().ballot.locks.count({issuer,previous})) return;
    if (s.heads.emplace(issuer,string(32,0)).first->second!=previous) {
        s.orphans.emplace(std::make_pair(issuer,previous),block);
        return;
    }
    auto leaves=s.validator().history[issuer];
    auto identity=s.renewal.count(member) ? s.renewal.at(member) : trusted.at(member);
    leaves.push_back(char(member)+encode(identity));
    if (block!=s.heads.emplace(issuer,string(32,0)).first->second + leaves.back() + merkle(leaves)
        || (count==6 && !s.certified.count(issuer)))
        throw std::runtime_error("invalid parent, identity or root");
    if (!s.validator().ballot.propose(issuer,block)) return;
    auto digest=hash(block);
    if (options.consensus=="raft") {
        if (v!=issuer) send(v,issuer,'Y',member,digest);
    } else if (options.consensus!="poa") {
        for (int peer=1;peer<=count;++peer) if (peer!=v) send(v,peer,'Y',member,digest);
    }
    vote(v,v,digest);
}

void Experiment::vote(Id v,Id voter,const string& digest,char phase) {
    auto& s=nodes.at(v);
    auto& ballot=s.validator().ballot;
    if (ballot.committed.count(digest)) return;
    auto itBlock=ballot.proposals.find(digest);
    bool installed=itBlock!=ballot.proposals.end();
    Id leader=installed?owner(Id(itBlock->second.at(32))):0;
    auto action=s.validator().policy.step(options.consensus,count,v,leader,voter,phase,digest,installed);
    if (action.broadcast)
        for (int peer=1;peer<=count;++peer) if (peer!=v)
            send(v,peer,action.broadcast,Id(itBlock->second.at(32)),digest);
    if (!action.finalize) return;
    ballot.committed.insert(digest);
    const auto& block=s.validator().ballot.proposals.at(digest);
    Id issuer=owner(Id(block.at(32)));
    append(v,issuer,block);
    auto it=s.orphans.find({issuer,digest});
    if (it!=s.orphans.end()) {
        auto next=it->second;
        s.orphans.erase(it);
        propose(v,issuer,next);
    }
    if (issuer==v) {
        s.validator().queue.pop();
        if (!s.validator().queue.empty()) mine(v);
    }
}

void Experiment::append(Id v, Id issuer, const string& block) {
    auto& s = nodes.at(v);
    if (count==6 && !s.certified.count(issuer))
        throw std::runtime_error("issuer lacks CCA certificate");
    auto& head = s.heads.emplace(issuer,string(32,0)).first->second;
    Id member = block.at(32);
    string key=block.substr(33,block.size()-65);
    s.validator().history[issuer].push_back(char(member)+key);
    if (block.substr(0,32)!=head || !s.registry.emplace(member,key).second)
        throw std::runtime_error("broken chain or duplicate");
    auto hex=[](const string& bytes) {
        string result;
        for (unsigned char byte:bytes) {
            result+="0123456789abcdef"[byte>>4];
            result+="0123456789abcdef"[byte&15];
        }
        return result;
    };
    if (v==issuer)
        std::cout<<"commit "<<Metrics::now()<<" "<<+issuer<<" "<<s.validator().history[issuer].size()
                 <<" "<<+member<<" "<<hex(hash(block))<<" "<<hex(head)<<"\n";
    head = hash(block);
    metrics.commit(member,v==issuer);
    auto& chain = s.validator().chains[issuer];
    const double now = Simulator::Now().GetSeconds();
    blockDataTuple entry{member,issuer,Ipv6Address::GetAny(),key,{}};
    chain.AddBlock(Block(chain.GetBlockchainHeight()+1,issuer,
        chain.GetCurrentTopBlock()->GetMinerId(),block.size(),now,{{member,entry}},now));
}
