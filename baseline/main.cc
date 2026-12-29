#include <random>
#include "radio.h"
#include "sensor.h"
#include "options.h"
#include "metrics.h"
#include <ns3/error-model.h>
#include "payload.h"
#include "ledger.h"
#include "transport.h"
#include "blockchain.h"
#include <ns3/ipv6-address.h>
#include "auth.h"
#include <ns3/core-module.h>
#include <ns3/internet-module.h>
#include <ns3/point-to-point-module.h>
#include <set>
using namespace ns3;
using std::string;
using Id = uint8_t;
using Pair = std::pair<int,int>;
using namespace auth;

struct Station {
    Ptr<Node> node = CreateObject<Node>();
    Ptr<Socket> socket;
    Ptr<PeerTransport> tcp;
    Ptr<Sensor> sensor;
    std::map<Id,std::set<int>> accepted;
    Ipv4Address address;
    Key identity = generate();
    std::map<Id,string> registry, heads, pending, sessions;
    std::map<Id,Blockchain> chains;
    Ballot ballot;
    std::map<Id,std::vector<string>> history;
    std::queue<std::pair<Id,string>> queue;
    std::set<Id> certified;
    std::vector<string> changes;
    std::map<Id,Key> renewal;
    std::vector<string> journal;
    std::map<std::pair<Id,string>,string> orphans;
};

struct Experiment {
    std::unique_ptr<Radio> radio;
    std::map<Id,Id> targets;
    Metrics metrics;
    Options options;
    std::mt19937 mining;
    int count;
    std::map<Id,Station> nodes;
    std::map<Id,Id> parent;
    std::map<Id,Key> trusted;
    std::vector<Pair> edges;
    std::set<Pair> expected, delivered, confirmed, missing;
    std::set<Pair> readings;
    bool replay=false;
    int duplicates=0,receivedSamples=0;
    std::map<std::pair<int,int>,string> samples;
    int rejected = 0;
    int forwarded = 0;
    bool tamper;
    Key replacement;
    int denied=0;
    bool offline=false;
    int lost=0,recovered=0;

    Id owner(Id n) const {
        while (n > count) n = parent.at(n);
        return n;
    }
    Experiment(string mode, Options opts): options(opts), replay(opts.replay), tamper(opts.tamper) {
        RngSeedManager::SetSeed(opts.seed);
        mining.seed(opts.seed);
        bool tcp=opts.tcp;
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
        if (opts.lifecycle) replacement=generate();
        if (opts.outage && (count==4 || opts.extra))
            throw std::invalid_argument("outage fixture requires original private or layered topology");
        int last=parent.rbegin()->first;
        for (int i=1;i<=opts.extra;++i) {
            Id id=last+i;
            parent[id]=count==2 ? Id(i%2 ? 3 : 9) : Id(2+i%(count-1));
            if (i%2==0) expected.emplace(id-1,id);
        }
        for (auto [id,p] : parent) edges.emplace_back(id,p);
        for (auto [a,b] : edges) {
            std::cout<<"edge "<<a<<" "<<b<<"\n";
            nodes.try_emplace(a);
            nodes.try_emplace(b);
        }
        InternetStackHelper stack;
        for (auto& [id,s] : nodes) {
            stack.Install(s.node);
            if (id>count) {
                s.sensor=CreateObject<Sensor>();
                s.node->AddApplication(s.sensor);
            }
            // Provision enrollment identities out of band. Session traffic uses lookup results.
            trusted[id] = decode(encode(s.identity));
        }
        PointToPointHelper link;
        link.SetDeviceAttribute("DataRate",StringValue(std::to_string(opts.rate)+"Mbps"));
        link.SetChannelAttribute("Delay",TimeValue(MilliSeconds(opts.delay)));
        auto connect=[&](Id a,Id b) {
            auto devices=link.Install(nodes.at(a).node,nodes.at(b).node);
            if (opts.loss) for (auto it=devices.Begin();it!=devices.End();++it) {
                auto err=CreateObject<RateErrorModel>();
                err->SetUnit(RateErrorModel::ERROR_UNIT_PACKET);
                err->SetRate(opts.loss/1e6);
                (*it)->SetAttribute("ReceiveErrorModel",PointerValue(err));
            }
            return devices;
        };
        if (tcp) {
            std::map<Id,std::map<Id,Ipv6Address>> graph;
            Ipv6AddressHelper ip;
            ip.SetBase(Ipv6Address("2001:db8::"),Ipv6Prefix(64));
            for (auto [a,b]:edges) {
                auto iface=ip.Assign(connect(a,b));
                graph[a][b]=iface.GetAddress(1,1);
                graph[b][a]=iface.GetAddress(0,1);
                ip.NewNetwork();
            }
            for (auto& [id,s]:nodes) {
                s.tcp=CreateObject<PeerTransport>();
                s.node->AddApplication(s.tcp);
                s.tcp->setup(id,graph,[this,id](string frame){ handle(id,frame); });
            }
            return;
        }
        Ipv4AddressHelper ip;
        ip.SetBase("192.168.0.0","255.255.255.252");
        for (auto [a,b] : edges) {
            auto iface = ip.Assign(connect(a,b));
            nodes.at(a).address = iface.GetAddress(0);
            nodes.at(b).address = iface.GetAddress(1);
            ip.NewNetwork();
        }
        Ipv4GlobalRoutingHelper::PopulateRoutingTables();
        for (auto& [id,s] : nodes) {
            s.socket = Socket::CreateSocket(s.node,UdpSocketFactory::GetTypeId());
            if (s.socket->Bind(InetSocketAddress(Ipv4Address::GetAny(),5555)) < 0)
                throw std::runtime_error("bind failed");
            s.socket->SetRecvCallback(MakeCallback(&Experiment::receive,this).Bind(id));
        }
    }

    // Signed binary frame: operation, origin, destination, subject, payload, RSA signature.
    void send(Id from, Id to, char op, Id subject, string body = {}) {
        auto& src = nodes.at(from);
        string frame{op,char(from),char(to),char(subject)};
        frame += body;
        frame += sign(src.identity,frame);
        if (tamper && op == 'S') frame.back() ^= 1;
        transmit(from,to,frame);
        if (op=='D' && replay) transmit(from,to,frame);
    }

    void transmit(Id from,Id to,string frame) {
        metrics.outbound(from,Id(frame[3]),frame[0],frame.size());
        if (options.cryptoUs) {
            Simulator::Schedule(MicroSeconds(options.cryptoUs),&Experiment::wire,this,from,to,frame);
            return;
        }
        wire(from,to,frame);
    }

    void wire(Id from,Id to,string frame) {
        auto& src=nodes.at(from);
        if (options.outage && count==6 && to==1 && (frame[0]=='B'||frame[0]=='Y'))
            src.journal.push_back(frame);
        if (src.tcp) return src.tcp->send(frame);
        auto packet = Create<Packet>(bytes(frame),frame.size());
        if (src.socket->SendTo(packet,0,InetSocketAddress(nodes.at(to).address,5555)) < 0)
            throw std::runtime_error("send failed");
    }

    void receive(Id id, Ptr<Socket> socket) {
        while (auto packet = socket->Recv()) {
            string raw(packet->GetSize(),0);
            packet->CopyData(bytes(raw),raw.size());
            handle(id,raw);
        }
    }
    void handle(Id id,const string& raw) {
            if (raw.size()<260 || Id(raw[2])!=id) throw std::runtime_error("invalid frame");
            Id from = raw[1], who = raw[3];
            if (offline && ((count==6 && id==1) || (count==2 && id==3 && raw[0]=='G'))) {
                ++lost;
                return;
            }
            metrics.rxBytes+=raw.size();
            metrics.inbound(id,from,who,raw[0]);
            auto& s = nodes.at(id);
            string body = raw.substr(4,raw.size()-260);
            // Session peers must have been resolved through the local validator.
            if (raw[0]=='S' && !s.registry.count(from)) {
                s.pending[from] = raw;
                send(id,owner(id),'Q',from);
                return;
            }
            process(id,from,who,body,raw);
    }

    void process(Id id, Id from, Id who, const string& body, const string& raw) {
        auto& s = nodes.at(id);
        char op = raw[0];
        auto k = (op=='S' || op=='A' || op=='D') ? decode(s.registry.at(from)) : trusted.at(from);
        if (op=='R' && s.renewal.count(from)) k=s.renewal.at(from);
        if (!verify(k,raw.substr(0,raw.size()-256),raw.substr(raw.size()-256))) {
            if (op!='S') throw std::runtime_error("bad control signature");
            ++rejected;
            return;
        }
        switch (op) {
        case 'X': { // Ordered, signed CCA changes during a quiescent interval.
            if (!options.lifecycle || id>count || from!=1 || body.size()<2 ||
                Id(body[0])!=s.changes.size()+1) throw std::runtime_error("invalid authority epoch");
            switch (body[1]) {
            case '-':
                if (who==1 || !s.certified.erase(who)) throw std::runtime_error("invalid removal");
                break;
            case '+':
                if (who>count || body.substr(2)!=encode(trusted.at(who)) ||
                    !s.certified.insert(who).second) throw std::runtime_error("invalid admission");
                break;
            case 'R':
                if (!s.registry.erase(who)) throw std::runtime_error("invalid revocation");
                break;
            case 'U':
                if (s.registry.count(who)) throw std::runtime_error("key still active");
                s.renewal[who]=decode(body.substr(2));
                break;
            default: throw std::runtime_error("bad authority event");
            }
            s.changes.push_back(raw);
            break;
        }
        case 'H': // Rejoin: request the missing signed proposals and votes.
            if (!options.outage || count!=6 || from!=1 || id>count)
                throw std::runtime_error("unexpected sync request");
            for (const auto& frame:s.journal) {
                ++recovered;
                if (s.tcp) s.tcp->send(frame);
                else {
                    auto copy=frame;
                    auto p=Create<Packet>(bytes(copy),copy.size());
                    if (s.socket->SendTo(p,0,InetSocketAddress(nodes.at(1).address,5555))<0)
                        throw std::runtime_error("sync failed");
                }
                metrics.bytes+=frame.size();
                ++metrics.sent;
            }
            break;
        case 'C': // The CCA authorizes validator identities before enrollment.
            if (count!=6 || id!=1 || from>count || who!=from || body!=encode(k))
                throw std::runtime_error("bad certification request");
            for (int v=1; v<=count; ++v) send(1,v,'V',who,body);
            break;
        case 'V':
            if (count!=6 || from!=1 || id>count || who>count || body!=encode(trusted.at(who)))
                throw std::runtime_error("bad certificate");
            s.certified.insert(who);
            break;
        case 'G': // Gateways check the child's signed enrollment before forwarding it.
            if (count!=2 || parent.at(from)!=id || id<=count || who!=from || body!=encode(k))
                throw std::runtime_error("bad gateway enrollment");
            std::cout<<"gateway "<<+who<<" "<<+id<<"\n";
            ++forwarded;
            send(id,owner(id),'F',who,raw);
            break;
        case 'F': {
            if (count!=2 || parent.at(who)!=from || owner(from)!=id || !s.registry.count(from))
                throw std::runtime_error("unknown gateway");
            string request{'G',char(who),char(from),char(who)};
            request += encode(trusted.at(who));
            if (body.size()!=request.size()+256 || body.compare(0,request.size(),request)!=0 ||
                !verify(trusted.at(who),request,body.substr(request.size())))
                throw std::runtime_error("invalid child enrollment");
            enroll(id,who,request.substr(4));
            break;
        }
        case 'R': { // Enrollment creates one hash-linked record at the owning validator.
            if (id!=parent.at(from) || id>count || who!=from || body!=encode(k) || s.registry.count(from))
                { ++denied; break; }
            enroll(id,from,body);
            break;
        }
        case 'B':
            if (id>count || from>count || owner(who)!=from || Id(body.at(32))!=who)
                throw std::runtime_error("invalid issuer");
            propose(id,from,body);
            break;
        case 'Y':
            if (id>count || from>count) throw std::runtime_error("invalid vote");
            if (count==6 && from!=1 && !s.certified.count(from)) { ++denied; break; }
            vote(id,from,body);
            break;
        case 'Q':
            if (owner(from)!=id || !s.registry.count(from)) throw std::runtime_error("unknown client");
            if (s.registry.count(who)) send(id,from,'K',who,s.registry.at(who));
            else send(id,from,'N',who);
            break;
        case 'N':
            if (from!=owner(id)) throw std::runtime_error("invalid responder");
            std::cout<<"miss "<<+id<<" "<<+who<<"\n";
            missing.emplace(id,who);
            break;
        case 'K': {
            if (from!=owner(id)) throw std::runtime_error("invalid responder");
            s.registry[who] = body;
            if (s.pending.count(who)) {
                auto frame = s.pending.at(who);
                s.pending.erase(who);
                process(id,who,frame[3],frame.substr(4,frame.size()-260),frame);
            } else {
                string secret(32,0);
                require(RAND_bytes(bytes(secret),secret.size())==1);
                s.sessions[who] = secret;
                send(id,who,'S',who,wrap(decode(body),secret));
            }
            break;
        }
        case 'S': {
            if (who!=id || s.sessions.count(from)) throw std::runtime_error("unexpected session");
            auto secret = wrap(s.identity,body,true);
            s.sessions[from] = secret;
            std::cout<<"secret "<<+from<<" "<<+id<<"\n";
            delivered.emplace(from,id);
            send(id,from,'A',from,hash("ack"+secret));
            break;
        }
        case 'A':
            if (who!=id || body!=hash("ack"+s.sessions.at(from))) throw std::runtime_error("bad ack");
            confirmed.emplace(id,from);
            for (int seq=0;seq<options.samples;++seq) {
                Simulator::Schedule(MilliSeconds(10*seq),[this,id,from,seq] {
                    if (radio) radio->sample(id,seq);
                    else forward(id,nodes.at(id).sensor->sample(id,seq));
                });
            }
            std::cout << Simulator::Now().GetSeconds() << "s confirmed " << +id << " -> " << +from << "\n";
            break;
        case 'D': {
            string data=payload(s.sessions.at(from),body,true);
            auto comma=data.find(',');
            int seq=std::stoi(data.substr(comma+1));
            if (who!=id || samples.at({from,seq})!=data) throw std::runtime_error("invalid sample");
            if (!s.accepted[from].insert(seq).second) { ++duplicates; break; }
            ++receivedSamples;
            readings.emplace(from,id);
            break;
        }
        default: throw std::runtime_error("unknown operation");
        }
    }

    void enroll(Id id, Id member, const string& key) {
        auto& s = nodes.at(id);
        s.queue.emplace(member,key);
        std::cout<<"enroll "<<+member<<" "<<+id<<"\n";
        if (s.queue.size()==1) mine(id);
    }

    // Fixed or geometric proposal delay, in 1 ms bins as in the legacy validator.
    void mine(Id issuer) {
        int delay=options.blockMs;
        if (options.meanMs)
            delay=std::geometric_distribution<int>(1.0/(options.meanMs+1))(mining);
        metrics.miningMs+=delay;
        Simulator::Schedule(MilliSeconds(delay),&Experiment::publish,this,issuer);
    }

    void publish(Id id) {
        auto& s=nodes.at(id);
        auto [member,key]=s.queue.front();
        metrics.proposal[member]=Metrics::now();
        auto leaves=s.history[id];
        leaves.push_back(char(member)+key);
        string block=s.heads.emplace(id,string(32,0)).first->second + char(member) + key + merkle(leaves);
        for (int v=1; v<=count; ++v) if (v!=id) send(id,v,'B',member,block);
        propose(id,id,block);
    }

    void propose(Id v, Id issuer, const string& block) {
        auto& s=nodes.at(v);
        Id member=block.at(32);
        auto previous=block.substr(0,32);
        if (s.ballot.locks.count({issuer,previous})) return;
        if (s.heads.emplace(issuer,string(32,0)).first->second!=previous) {
            s.orphans.emplace(std::make_pair(issuer,previous),block);
            return;
        }
        auto leaves=s.history[issuer];
        auto identity=s.renewal.count(member) ? s.renewal.at(member) : trusted.at(member);
        leaves.push_back(char(member)+encode(identity));
        if (block!=s.heads.emplace(issuer,string(32,0)).first->second + leaves.back() + merkle(leaves)
            || (count==6 && !s.certified.count(issuer)))
            throw std::runtime_error("invalid parent, identity or root");
        if (!s.ballot.propose(issuer,block)) return;
        auto digest=hash(block);
        for (int peer=1;peer<=count;++peer) if (peer!=v) send(v,peer,'Y',member,digest);
        vote(v,v,digest);
    }

    void vote(Id v,Id voter,const string& digest) {
        auto& s=nodes.at(v);
        if (!s.ballot.vote(voter,digest,count)) return;
        const auto& block=s.ballot.proposals.at(digest);
        Id issuer=owner(Id(block.at(32)));
        append(v,issuer,block);
        auto it=s.orphans.find({issuer,digest});
        if (it!=s.orphans.end()) {
            auto next=it->second;
            s.orphans.erase(it);
            propose(v,issuer,next);
        }
        if (issuer==v) {
            s.queue.pop();
            if (!s.queue.empty()) mine(v);
        }
    }

    void append(Id v, Id issuer, const string& block) {
        auto& s = nodes.at(v);
        if (count==6 && !s.certified.count(issuer))
            throw std::runtime_error("issuer lacks CCA certificate");
        auto& head = s.heads.emplace(issuer,string(32,0)).first->second;
        Id member = block.at(32);
        string key=block.substr(33,block.size()-65);
        s.history[issuer].push_back(char(member)+key);
        if (block.substr(0,32)!=head || !s.registry.emplace(member,key).second)
            throw std::runtime_error("broken chain or duplicate");
        head = hash(block);
        metrics.commit(member,v==issuer);
        auto& chain = s.chains[issuer];
        const double now = Simulator::Now().GetSeconds();
        blockDataTuple entry{member,issuer,Ipv6Address::GetAny(),key,{}};
        chain.AddBlock(Block(chain.GetBlockchainHeight()+1,issuer,
            chain.GetCurrentTopBlock()->GetMinerId(),block.size(),now,{{member,entry}},now));
    }

    std::set<Pair> absent;
    void schedule() {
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
        for (auto [id,p] : parent) {
            t+=20;
            if (id>=16 && count==6 && t==500) t+=20;
            Simulator::Schedule(MilliSeconds(scale*(id==14 ? 500 : t)),[this,id,p] {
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
    void forward(Id id,const string& data) {
        auto dst=targets.at(id);
        int seq=std::stoi(data.substr(data.find(',')+1));
        samples[{id,seq}]=data;
        send(id,dst,'D',dst,payload(nodes.at(id).sessions.at(dst),data));
    }
    bool run() {
        if (!options.radio.empty())
            radio=std::make_unique<Radio>(options.radio,[this](Id id,string data){ forward(id,data); });
        for(auto [a,b]:expected) {
            targets[a]=b;
            if (radio) radio->attach(a,nodes.at(a).node);
        }
        auto start = options.radio=="zigbee" ? Seconds(7) : (nodes.at(1).tcp || radio) ? Seconds(2) : Seconds(0);
        Simulator::Schedule(start,&Experiment::schedule,this);
        double duration=(2+options.extra*.02+options.samples*.01-.01)*options.scale();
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
            for (auto& [issuer,chain] : s.chains) {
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
};

int main(int argc,char** argv) {
    if (argc<2) return 2;
    try {
        Experiment experiment(argv[1],Options(argc,argv));
        bool ok=experiment.run();
        experiment.radio.reset();
        Simulator::Destroy();
        return ok ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
