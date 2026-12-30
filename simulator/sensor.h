#pragma once
#include <ns3/application.h>
#include <ns3/random-variable-stream.h>
#include <string>

// Synthetic sensor values are sampled only after positive key confirmation.
class Sensor : public ns3::Application {
    ns3::Ptr<ns3::UniformRandomVariable> rng=ns3::CreateObject<ns3::UniformRandomVariable>();
public:
    virtual std::string sample(int id,int sequence) {
        return std::to_string(id)+","+std::to_string(sequence)+","+
            std::to_string(rng->GetInteger(180,300))+","+
            std::to_string(rng->GetInteger(30,80))+","+
            std::to_string(rng->GetInteger(0,1));
    }
};
