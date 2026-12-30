#pragma once
#include "profiles.h"
#include <ns3/wifi-module.h>
#include "sensor.h"
#include "zigbee.h"
#include <ns3/lte-module.h>
#include <ns3/lr-wpan-helper.h>
#include <ns3/sixlowpan-helper.h>
#include <ns3/mobility-helper.h>
#include <ns3/internet-module.h>
#include <ns3/point-to-point-helper.h>

// The radio carries a raw reading from a nearby transducer to the station.
// The station then encrypts and forwards it over the authenticated session.
class Radio {
    using Id=uint8_t;
    using ChannelSocket=ns3::Ptr<ns3::Socket>;
    std::map<Id,ChannelSocket> tx,rx;
    std::map<Id,ns3::Address> destinations;
    std::map<Id,ns3::Ptr<Sensor>> sensors;
    ns3::Ptr<ns3::LteHelper> lte;
    ns3::Ptr<ns3::PointToPointEpcHelper> epc;
    ns3::Ptr<ns3::Node> enb;
    ns3::NetDeviceContainer base;
    ns3::Ipv4AddressHelper subnet;
    std::unique_ptr<ns3::LrWpanHelper> pan;
    std::function<void(Id,std::string)> deliver;
    Airtime budget;
    std::string profile;
    bool cellular;
    bool useZigbee;
    std::map<Id,std::unique_ptr<ZigbeeLink>> zig;


    void read(Id id,ChannelSocket s) {
        while (auto packet=s->Recv()) {
            std::string data(packet->GetSize(),0);
            packet->CopyData(reinterpret_cast<uint8_t*>(data.data()),data.size());
            deliver(id,data);
        }
    }
public:
    Radio(const std::string& mode,std::function<void(Id,std::string)> callback):
        deliver(std::move(callback)),profile(mode),cellular(mode=="lte"),useZigbee(mode=="zigbee") {
        using namespace ns3;
        if (profile=="wifi6") subnet.SetBase("172.20.0.0","255.255.255.252");
        if (profile!="lte" && profile!="6lowpan") return;
        if (!cellular) {
            pan=std::make_unique<LrWpanHelper>();
            return;
        }
        epc=CreateObject<PointToPointEpcHelper>();
        lte=CreateObject<LteHelper>();
        lte->SetEpcHelper(epc);
        enb=CreateObject<Node>();
        MobilityHelper mobility;
        mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
        mobility.Install(enb);
        base=lte->InstallEnbDevice(NodeContainer(enb));
        subnet.SetBase("172.16.0.0","255.255.255.252");
    }
    void attach(Id id,ns3::Ptr<ns3::Node> station) {
        using namespace ns3;
        auto device=CreateObject<Node>();
        MobilityHelper mobility;
        mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
        mobility.Install(device);
        device->GetObject<MobilityModel>()->SetPosition(Vector(2,0,0));
        InternetStackHelper stack;
        stack.Install(device);
        sensors[id]=CreateObject<Sensor>();
        device->AddApplication(sensors[id]);
        if (!cellular && !pan && profile!="wifi6" && !useZigbee) return;
        if (useZigbee) {
            mobility.Install(station);
            zig[id]=std::make_unique<ZigbeeLink>(device,station,[this,id](std::string data){ deliver(id,data); });
            return;
        }
        tx[id]=Socket::CreateSocket(device,UdpSocketFactory::GetTypeId());
        rx[id]=Socket::CreateSocket(station,UdpSocketFactory::GetTypeId());
        if (profile=="wifi6") {
            mobility.Install(station);
            WifiHelper wifi;
            wifi.SetStandard(WIFI_STANDARD_80211ax);
            wifi.SetRemoteStationManager("ns3::ConstantRateWifiManager","DataMode",StringValue("HeMcs0"),
                "ControlMode",StringValue("OfdmRate6Mbps"));
            YansWifiPhyHelper phy;
            phy.SetChannel(YansWifiChannelHelper::Default().Create());
            WifiMacHelper mac;
            auto ssid=Ssid("iot-"+std::to_string(id));
            mac.SetType("ns3::ApWifiMac","Ssid",SsidValue(ssid));
            auto pair=wifi.Install(phy,mac,station);
            mac.SetType("ns3::StaWifiMac","Ssid",SsidValue(ssid));
            pair.Add(wifi.Install(phy,mac,device));
            auto iface=subnet.Assign(pair);
            subnet.NewNetwork();
            destinations[id]=InetSocketAddress(iface.GetAddress(0),7777);
        } else if (cellular) {
            PointToPointHelper link;
            link.SetDeviceAttribute("DataRate",StringValue("100Mbps"));
            auto iface=subnet.Assign(link.Install(epc->GetPgwNode(),station));
            subnet.NewNetwork();
            auto ue=lte->InstallUeDevice(NodeContainer(device));
            epc->AssignUeIpv4Address(ue);
            Ipv4StaticRoutingHelper routing;
            auto ipv4=device->GetObject<Ipv4>();
            routing.GetStaticRouting(ipv4)->SetDefaultRoute(epc->GetUeDefaultGatewayAddress(),
                ipv4->GetInterfaceForDevice(ue.Get(0)));
            lte->Attach(ue.Get(0),base.Get(0));
            destinations[id]=InetSocketAddress(iface.GetAddress(1),7777);
        } else {
            mobility.Install(station);
            auto devices=pan->Install(NodeContainer(device,station));
            pan->CreateAssociatedPan(devices,100+id);
            SixLowPanHelper low;
            Ipv6AddressHelper addr;
            std::string prefix="fd00:"+std::to_string(id)+"::";
            addr.SetBase(Ipv6Address(prefix.c_str()),Ipv6Prefix(64));
            auto iface=addr.Assign(low.Install(devices));
            destinations[id]=Inet6SocketAddress(iface.GetAddress(1,1),7777);
        }
        if (rx[id]->Bind(destinations.at(id))<0) throw std::runtime_error("sensor bind");
        rx[id]->SetRecvCallback(MakeCallback(&Radio::read,this).Bind(id));
    }
    void sample(Id id,int seq) {
        auto data=sensors.at(id)->sample(id,seq);
        auto delay=budget.delay(id,profile,data.size());
        if (delay.IsStrictlyPositive()) {
            ns3::Simulator::Schedule(delay,[this,id,data]{deliver(id,data);});
            return;
        }
        auto p=ns3::Create<ns3::Packet>(reinterpret_cast<const uint8_t*>(data.data()),data.size());
        if (useZigbee) return zig.at(id)->send(p);
        if (tx.at(id)->SendTo(p,0,destinations.at(id))<0) throw std::runtime_error("radio send");
    }
};
