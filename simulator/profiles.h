#pragma once
#include <ns3/core-module.h>
#include <algorithm>
#include <cmath>
#include <map>

// Synthetic one-way airtime. Each source has one FIFO transmitter.
struct Airtime {
    std::map<int,ns3::Time> idle;
    ns3::Time delay(int source,const std::string& mode,size_t size) {
        using namespace ns3;
        double us=0;
        if (mode=="lorawan-airtime") {
            // SF7, 125 kHz, CR 4/5, explicit header, CRC, 8-symbol preamble.
            double symbols=8+5*std::ceil((8.0*(size+13)-28+28+16)/28);
            us=(12.25+symbols)*1024;
        } else if (mode=="ble-airtime") {
            // One LE 1M data PDU plus interframe spacing.
            us=8*(size+10)+150;
        } else if (mode=="nr-slot") {
            // One scheduled 30 kHz slot, one sample per slot.
            us=500;
        } else return Time(0);
        auto now=Simulator::Now();
        auto& end=idle[source];
        end=std::max(now,end)+MicroSeconds(uint64_t(std::ceil(us)));
        return end-now;
    }
};
