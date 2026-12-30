#pragma once
#include <ns3/zigbee-module.h>
#include <ns3/lr-wpan-module.h>
#include <functional>

// A dedicated two-device PAN for each transducer and its station.
class ZigbeeLink {
    ns3::LrWpanHelper medium;
    ns3::Ptr<ns3::zigbee::ZigbeeNwk> coordinator,source;
    std::function<void(std::string)> deliver;
    void indication(ns3::zigbee::NldeDataIndicationParams,ns3::Ptr<ns3::Packet> packet) {
        std::string data(packet->GetSize(),0);
        packet->CopyData(reinterpret_cast<uint8_t*>(data.data()),data.size());
        deliver(data);
    }
public:
    ZigbeeLink(ns3::Ptr<ns3::Node> device,ns3::Ptr<ns3::Node> station,
               std::function<void(std::string)> callback):deliver(std::move(callback)) {
        using namespace ns3;
        using namespace ns3::zigbee;
        auto devices=medium.Install(NodeContainer(station,device));
        auto network=Mac64Address::Allocate(),child=Mac64Address::Allocate();
        devices.Get(0)->GetObject<lrwpan::LrWpanNetDevice>()->GetMac()->SetExtendedAddress(network);
        devices.Get(1)->GetObject<lrwpan::LrWpanNetDevice>()->GetMac()->SetExtendedAddress(child);
        ZigbeeHelper helper;
        helper.SetNwkLayerOnly();
        auto stacks=helper.Install(devices);
        coordinator=stacks.Get(0)->GetNwk();
        source=stacks.Get(1)->GetNwk();
        coordinator->SetNldeDataIndicationCallback(MakeCallback(&ZigbeeLink::indication,this));

        NlmeNetworkFormationRequestParams formation;
        formation.m_scanDuration=0;
        formation.m_scanChannelList.channelsField[0]=zigbee::ALL_CHANNELS;
        formation.m_superFrameOrder=formation.m_beaconOrder=15;
        Simulator::Schedule(MilliSeconds(6),&ZigbeeNwk::NlmeNetworkFormationRequest,coordinator,formation);
        zigbee::CapabilityInformation caps;
        caps.SetDeviceType(zigbee::MacDeviceType::ROUTER);
        caps.SetAllocateAddrOn(true);
        NlmeDirectJoinRequestParams admit;
        admit.m_deviceAddr=child;
        admit.m_capabilityInfo=caps.GetCapability();
        Simulator::Schedule(Seconds(5),&ZigbeeNwk::NlmeDirectJoinRequest,coordinator,admit);
        NlmeJoinRequestParams join;
        join.m_extendedPanId=network.ConvertToInt();
        join.m_rejoinNetwork=JoiningMethod::DIRECT_OR_REJOIN;
        join.m_scanChannelList.channelsField[0]=zigbee::ALL_CHANNELS;
        join.m_capabilityInfo=caps.GetCapability();
        Simulator::Schedule(MilliSeconds(5500),&ZigbeeNwk::NlmeJoinRequest,source,join);
        Simulator::Schedule(Seconds(6),&ZigbeeNwk::NlmeStartRouterRequest,source,NlmeStartRouterRequestParams{});
    }
    void send(ns3::Ptr<ns3::Packet> packet) {
        ns3::zigbee::NldeDataRequestParams params;
        params.m_dstAddr=coordinator->GetNetworkAddress();
        params.m_nsduLength=packet->GetSize();
        params.m_discoverRoute=1;
        params.m_radius=2;
        source->NldeDataRequest(params,packet);
    }
};
