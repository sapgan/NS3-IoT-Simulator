#pragma once
#include "topology.h"
#include "blockchain.h"
#include "ledger.h"
#include "consensus.h"
#include "sensor.h"
#include <ns3/node.h>
#include <queue>

class ValidatorStation : public ns3::Node {
public:
    static ns3::TypeId GetTypeId() {
        static auto type=ns3::TypeId("iot::ValidatorStation").SetParent<ns3::Node>().AddConstructor<ValidatorStation>();
        return type;
    }
    std::map<Id,ns3::Blockchain> chains;
    Ballot ballot;
    Consensus policy;
    std::map<Id,std::vector<std::string>> history;
    std::queue<std::pair<Id,std::string>> queue;
};

class GatewayStation : public ns3::Node {
    std::set<Id> children;
public:
    static ns3::TypeId GetTypeId() {
        static auto type=ns3::TypeId("iot::GatewayStation").SetParent<ns3::Node>().AddConstructor<GatewayStation>();
        return type;
    }
    void accept(Id id) { children.insert(id); }
    bool registered(Id id) const { return children.count(id); }
};

class EndpointStation : public ns3::Node {
public:
    static ns3::TypeId GetTypeId() {
        static auto type=ns3::TypeId("iot::EndpointStation").SetParent<ns3::Node>().AddConstructor<EndpointStation>();
        return type;
    }
    virtual ns3::Ptr<Sensor> installSensor() {
        auto sensor=ns3::CreateObject<Sensor>();
        AddApplication(sensor);
        return sensor;
    }
};
