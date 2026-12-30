#include "experiment.h"

void Experiment::schedule() {
    const int scale=options.scale();
    if (count==6) {
        for (int v=2; v<=count; ++v)
            Simulator::Schedule(MilliSeconds(1),[this,v] {
                send(v,1,'C',v,encode(nodes.at(v).identity));
            });
    }
    if (options.outage) {
        Simulator::Schedule(MilliSeconds(32*scale),[this]{ offline=true; });
        Simulator::Schedule(MilliSeconds(235*scale),[this]{
            offline=false;
            if (count==6) {
                for (int v=2;v<=count;++v) send(1,v,'H',1);
            } else {
                // Reconnect gateway 3's children and retry their failed registrations.
                for (Id child:{4,5,6}) {
                    send(child,3,'G',child,encode(nodes.at(child).identity));
                    ++recovered;
                }
            }
        });
    }
    if (options.lifecycle) {
        auto change=[this,scale](int ms,Id epoch,Id member,char action,string key={}) {
            Simulator::Schedule(MilliSeconds(scale*ms),[this,epoch,member,action,key]{
                for(int v=1;v<=count;++v)
                    send(1,v,'X',member,string{char(epoch),action}+key);
            });
        };
        change(560,1,6,'-');
        Simulator::Schedule(MilliSeconds(590*scale),[this]{
            send(6,2,'Y',12,hash("inactive"));
            send(7,2,'R',7,encode(nodes.at(7).identity));
            send(8,2,'R',9,encode(nodes.at(8).identity));
        });
        change(620,2,6,'+',encode(trusted.at(6)));
        change(670,3,12,'R');
        absent.emplace(11,12);
        Simulator::Schedule(MilliSeconds(710*scale),[this]{send(11,6,'Q',12);});
        change(760,4,12,'U',encode(replacement));
        Simulator::Schedule(MilliSeconds(810*scale),[this]{
            nodes.at(12).identity=replacement;
            send(12,6,'R',12,encode(replacement));
        });
    }
    int t=20;
    std::vector<Pair> order(parent.begin(),parent.end());
    if (!options.attachments.empty())
        std::stable_partition(order.begin(),order.end(),[this](auto item){return gateways.count(item.first);});
    for (auto [id,p] : order) {
        t+=20;
        if (id>=16 && count==6 && t==500) t+=20;
        Simulator::Schedule(MilliSeconds(scale*(count==6 && id==14 ? 500 : t)),[this,id,p] {
            send(id,p,p>count ? 'G' : 'R',id,encode(nodes.at(id).identity));
        });
    }
    if (count==6) {
        absent.emplace(13,14);
        Simulator::Schedule(MilliSeconds(scale*350),[this]{ send(13,5,'Q',14); });
    }
    for (auto [a,b] : expected)
        Simulator::Schedule(MilliSeconds(scale*(1000+options.extra*20)),[this,a,b]{ send(a,owner(a),'Q',b); });
}

void Experiment::forward(Id id,const string& data) {
    auto dst=targets.at(id);
    int seq=std::stoi(data.substr(data.find(',')+1));
    samples[{id,seq}]=data;
    send(id,dst,'D',dst,payload(nodes.at(id).sessions.at(dst),header(options.format,seq,data.size())+data));
}

bool Experiment::run() {
    if (!options.radio.empty())
        radio=std::make_unique<Radio>(options.radio,[this](Id id,string data){ forward(id,data); });
    for(auto [a,b]:expected) {
        targets[a]=b;
        if (radio) radio->attach(a,nodes.at(a).node);
    }
    auto start = options.radio=="zigbee" ? Seconds(7) : (nodes.at(1).tcp || radio) ? Seconds(2) : Seconds(0);
    Simulator::Schedule(start,&Experiment::schedule,this);
    double duration=(2+options.extra*.02+options.samples*.01-.01)*options.scale();
    if (options.radio=="6lowpan") duration+=.25*targets.size();
    if (options.radio=="lorawan-airtime") duration+=options.samples*.1;
    Simulator::Stop(start+Seconds(duration));
    Simulator::Run();
    bool ok = missing==absent;
    if (options.outage) {
        std::cout<<"outage lost="<<lost<<" retransmitted="<<recovered<<"\n";
        ok &= lost>0 && recovered>=lost;
    }
    ok &= forwarded==(count==2 ? 6+options.extra : 0);
    for (int v=1; v<=count; ++v) {
        auto& s=nodes.at(v);
        if (count==6) ok &= s.certified.size()==5;
        ok &= s.orphans.empty();
        ok &= s.heads==nodes.at(1).heads;
        size_t records = 0;
        for (auto& [issuer,chain] : s.validator().chains) {
            records += chain.GetBlockchainHeight();
            ok &= chain.GetTotalBlocks()==chain.GetBlockchainHeight()+1;
            ok &= chain.GetCurrentTopBlock()->GetMinerId()==issuer;
        }
        ok &= records==parent.size()+int(options.lifecycle);
        if (options.lifecycle) ok &= s.changes.size()==4 && denied==3;
        for (auto [id,p] : parent) ok &= s.registry.at(id)==encode(nodes.at(id).identity);
    }
    for (auto& [id,s] : nodes) {
        ok &= s.pending.empty();
        if (gateways.count(id)) {
            auto gateway=s.node->GetObject<GatewayStation>();
            for (auto [child,p]:parent) if (p==id) ok &= gateway->registered(child);
        }
        if (s.socket) s.socket->Close();
    }
    if (tamper) ok &= rejected==int(expected.size()) && delivered.empty() && confirmed.empty() && readings.empty();
    else ok &= rejected==0 && delivered==expected && confirmed==expected && readings==expected
               && receivedSamples==int(expected.size())*options.samples
               && duplicates==(replay ? receivedSamples : 0);
    std::cout << "nodes=" << nodes.size() << " links=" << edges.size()
              << " records/validator=" << nodes.at(1).registry.size()
              << " readings=" << receivedSamples << " duplicates=" << duplicates
              << " missing=" << missing.size() << " rejected=" << rejected
              << (ok ? " PASS\n" : " FAIL\n");
    metrics.report(duration,ok,options.txNj,options.rxNj);
    return ok;
}
