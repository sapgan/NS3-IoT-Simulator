#include "experiment.h"

Experiment::Experiment(string mode, Options opts): Topology(mode,opts), options(opts), replay(opts.replay), tamper(opts.tamper) {
    RngSeedManager::SetSeed(opts.seed);
    mining.seed(opts.seed);
    bool tcp=opts.tcp;
    if (opts.lifecycle) replacement=generate();
    for (auto [a,b] : edges) {
        std::cout<<"edge "<<a<<" "<<b<<"\n";
        nodes.try_emplace(a);
        nodes.try_emplace(b);
    }
    InternetStackHelper stack;
    for (auto& [id,s] : nodes) {
        if (id<=count) s.node=CreateObject<ValidatorStation>();
        else if (gateways.count(id)) s.node=CreateObject<GatewayStation>();
        else {
            auto device=CreateObject<EndpointStation>();
            s.sensor=device->installSensor();
            s.node=device;
        }
        stack.Install(s.node);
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

void Experiment::send(Id from, Id to, char op, Id subject, string body) {
    auto& src = nodes.at(from);
    string frame{op,char(from),char(to),char(subject)};
    frame += body;
    frame += sign(src.identity,frame,options.signature=="pss");
    if (tamper && op == 'S') frame.back() ^= 1;
    transmit(from,to,frame);
    if (op=='D' && replay) transmit(from,to,frame);
}

void Experiment::transmit(Id from,Id to,string frame) {
    metrics.outbound(from,Id(frame[3]),frame[0],frame.size());
    if (options.cryptoUs) {
        Simulator::Schedule(MicroSeconds(options.cryptoUs),&Experiment::wire,this,from,to,frame);
        return;
    }
    wire(from,to,frame);
}

void Experiment::wire(Id from,Id to,string frame) {
    auto& src=nodes.at(from);
    std::cout<<"frame "<<Metrics::now()<<" "<<+from<<" "<<+to<<" "<<frame[0]<<" "<<frame.size()<<"\n";
    if (options.outage && count==6 && to==1 && (frame[0]=='B'||frame[0]=='Y'))
        src.journal.push_back(frame);
    if (src.tcp) return src.tcp->send(frame);
    auto packet = Create<Packet>(bytes(frame),frame.size());
    if (src.socket->SendTo(packet,0,InetSocketAddress(nodes.at(to).address,5555)) < 0)
        throw std::runtime_error("send failed");
}

void Experiment::receive(Id id, Ptr<Socket> socket) {
    while (auto packet = socket->Recv()) {
        string raw(packet->GetSize(),0);
        packet->CopyData(bytes(raw),raw.size());
        handle(id,raw);
    }
}

void Experiment::handle(Id id,const string& raw) {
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
