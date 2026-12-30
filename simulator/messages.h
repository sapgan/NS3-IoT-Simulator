#pragma once
#include <string>
#include <stdexcept>
#include <cstdint>

// Application formats inside the existing authenticated tunnel.
inline std::string header(const std::string& mode,int seq,size_t n) {
    if (mode=="raw") return {};
    if (mode=="mqtt") {
        // MQTT 3.1.1 QoS 0 PUBLISH, topic "readings".
        if (n+10>127) throw std::length_error("long publish");
        return std::string{char(0x30),char(10+n),0,8}+"readings";
    }
    if (mode=="coap") {
        // NON POST /readings, no token and a 16-bit message ID.
        return std::string{char(0x50),2,char(seq>>8),char(seq),char(0xb8)}+"readings"+char(0xff);
    }
    throw std::invalid_argument("unknown format");
}

inline std::string unpack(const std::string& mode,const std::string& frame) {
    auto offset=header(mode,0,0).size();
    if (frame.size()<=offset) throw std::runtime_error("truncated sample");
    auto data=frame.substr(offset);
    int seq=std::stoi(data.substr(data.find(',')+1));
    if (frame.substr(0,offset)!=header(mode,seq,data.size()))
        throw std::runtime_error("invalid sensor header");
    return data;
}
