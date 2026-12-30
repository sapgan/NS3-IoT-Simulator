#include "experiment.h"

void Experiment::process(Id id, Id from, Id who, const string& body, const string& raw) {
    auto& s = nodes.at(id);
    char op = raw[0];
    auto k = (op=='S' || op=='A' || op=='D') ? decode(s.registry.at(from)) : trusted.at(from);
    if (op=='R' && s.renewal.count(from)) k=s.renewal.at(from);
    if (!verify(k,raw.substr(0,raw.size()-256),raw.substr(raw.size()-256),options.signature=="pss")) {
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
        s.node->GetObject<GatewayStation>()->accept(who);
        ++forwarded;
        send(id,owner(id),'F',who,raw);
        break;
    case 'F': {
        if (count!=2 || parent.at(who)!=from || owner(from)!=id || !s.registry.count(from))
            throw std::runtime_error("unknown gateway");
        string request{'G',char(who),char(from),char(who)};
        request += encode(trusted.at(who));
        if (body.size()!=request.size()+256 || body.compare(0,request.size(),request)!=0 ||
            !verify(trusted.at(who),request,body.substr(request.size()),options.signature=="pss"))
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
    case 'Z':
    case 'Y':
        if (id>count || from>count) throw std::runtime_error("invalid vote");
        if (count==6 && from!=1 && !s.certified.count(from)) { ++denied; break; }
        vote(id,from,body,op);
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
            // Space neighboring PANs during address resolution on the shared channel.
            auto offset=options.radio=="6lowpan" ? 250*std::distance(targets.begin(),targets.find(id)) : 0;
            Simulator::Schedule(MilliSeconds(offset+10*seq),[this,id,from,seq] {
                if (radio) radio->sample(id,seq);
                else forward(id,nodes.at(id).sensor->sample(id,seq));
            });
        }
        std::cout << Simulator::Now().GetSeconds() << "s confirmed " << +id << " -> " << +from << "\n";
        break;
    case 'D': {
        string data=unpack(options.format,payload(s.sessions.at(from),body,true));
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
