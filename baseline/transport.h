#pragma once
#include <ns3/application.h>
#include <ns3/internet-module.h>
#include <functional>
#include <queue>

// One application per station. TCP peers forward signed frames hop by hop.
class PeerTransport : public ns3::Application {
    using Id = uint8_t;
    using Socket = ns3::Ptr<ns3::Socket>;
    Socket listener;
    std::map<Id,Socket> links;
    std::map<Socket,std::string> buffers;
    std::map<Id,Id> hop;
    Id self{};
    std::function<void(std::string)> deliver;

    void accept(Socket socket,const ns3::Address&) {
        buffers[socket] = {};
        socket->SetRecvCallback(ns3::MakeCallback(&PeerTransport::read,this));
    }
    void read(Socket socket) {
        auto& buffer = buffers.at(socket);
        while (auto packet = socket->Recv()) {
            if (!packet->GetSize()) break;
            auto offset = buffer.size();
            buffer.resize(offset+packet->GetSize());
            packet->CopyData(reinterpret_cast<uint8_t*>(buffer.data()+offset),packet->GetSize());
            while (buffer.size()>=2) {
                size_t n = 256*Id(buffer[0])+Id(buffer[1]);
                if (n<260 || n>4096) throw std::runtime_error("bad TCP frame length");
                if (buffer.size()<n+2) break;
                auto frame = buffer.substr(2,n);
                buffer.erase(0,n+2);
                send(frame);
            }
        }
    }
public:
    void setup(Id id, const std::map<Id,std::map<Id,ns3::Ipv6Address>>& graph,
               std::function<void(std::string)> callback) {
        self=id;
        deliver=std::move(callback);
        listener=ns3::Socket::CreateSocket(GetNode(),ns3::TcpSocketFactory::GetTypeId());
        if (listener->Bind(ns3::Inet6SocketAddress(ns3::Ipv6Address::GetAny(),5555))<0 ||
            listener->Listen()<0) throw std::runtime_error("TCP listener failed");
        listener->SetAcceptCallback(ns3::MakeNullCallback<bool,Socket,const ns3::Address&>(),
                                    ns3::MakeCallback(&PeerTransport::accept,this));
        std::queue<Id> pending;
        pending.push(id);
        hop[id]=id;
        while (!pending.empty()) {
            Id u=pending.front();
            pending.pop();
            for (auto& [v,addr]:graph.at(u)) if (!hop.count(v)) {
                hop[v]=u==id ? v : hop.at(u);
                pending.push(v);
            }
        }
        if (hop.size()!=graph.size()) throw std::runtime_error("disconnected graph");
        for (auto [peer,addr]:graph.at(id)) {
            auto s=ns3::Socket::CreateSocket(GetNode(),ns3::TcpSocketFactory::GetTypeId());
            links[peer]=s;
            ns3::Simulator::Schedule(ns3::MilliSeconds(1500),[s,addr] {
                if (s->Bind6()<0 || s->Connect(ns3::Inet6SocketAddress(addr,5555))<0)
                    throw std::runtime_error("TCP connection failed");
            });
        }
    }
    void send(const std::string& frame) {
        Id dst=frame.at(2);
        if (dst==self) { deliver(frame); return; }
        auto wire=std::string{char(frame.size()/256),char(frame.size()%256)}+frame;
        if (links.at(hop.at(dst))->Send(reinterpret_cast<const uint8_t*>(wire.data()),wire.size(),0)
            !=int(wire.size())) throw std::runtime_error("short TCP write");
    }
    void StopApplication() override {
        if (listener) listener->Close();
        for (auto& [id,s]:links) s->Close();
        for (auto& [s,b]:buffers) s->Close();
    }
};
