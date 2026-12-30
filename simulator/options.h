#pragma once
#include <algorithm>
#include <map>
#include <charconv>
#include <stdexcept>
#include <string>
struct Options {
    std::map<int,int> attachments;
    std::string consensus="majority",signature="rsa";
    std::string radio,format="raw";
    bool lifecycle=false,outage=false,tcp=false,tamper=false,replay=false;
    int cryptoUs=0,txNj=0,rxNj=0,blockMs=0,meanMs=0;
    int scale() const {
        return std::max({(delay+1)/2,(10+rate-1)/rate,1+(cryptoUs+999)/1000,
                         1+blockMs/10,1+meanMs/2});
    }
    int delay=2,rate=10,seed=1,loss=0,extra=0,samples=1;
    static int number(std::string s,int low,int high) {
        int n;
        auto [end,ec]=std::from_chars(s.data(),s.data()+s.size(),n);
        if (ec!=std::errc{} || end!=s.data()+s.size() || n<low || n>high)
            throw std::invalid_argument("invalid parameter: "+s);
        return n;
    }
    Options(int argc,char** argv) {
        for (int i=2;i<argc;++i) {
            std::string arg=argv[i];
            auto key=arg.substr(0,arg.find('='));
            auto value=arg.substr(key.size()+(key.size()<arg.size()));
            if (key=="--attach") {
                auto colon=value.find(':');
                if (colon==std::string::npos) throw std::invalid_argument("expected child:parent");
                attachments[number(value.substr(0,colon),1,255)]=number(value.substr(colon+1),1,255);
            }
            else if (arg=="--lifecycle") lifecycle=true;
            else if (arg=="--outage") outage=true;
            else if (arg=="--tcp6") tcp=true;
            else if (arg=="--tamper") tamper=true;
            else if (arg=="--replay") replay=true;
            else if (key=="--crypto-us") cryptoUs=number(value,0,10000);
            else if (key=="--tx-nj-byte") txNj=number(value,0,1000000);
            else if (key=="--rx-nj-byte") rxNj=number(value,0,1000000);
            else if (key=="--block-ms") blockMs=number(value,0,100);
            else if (key=="--mean-block-ms") meanMs=number(value,0,100);
            else if (key=="--delay-ms") delay=number(value,1,100);
            else if (key=="--rate-mbps") rate=number(value,1,1000);
            else if (key=="--consensus" && (value=="majority"||value=="poa"||value=="raft"||value=="pbft")) consensus=value;
            else if (key=="--signature" && (value=="rsa"||value=="pss")) signature=value;
            else if (key=="--format" && (value=="raw"||value=="mqtt"||value=="coap")) format=value;
            else if (key=="--radio" && (value=="lte"||value=="6lowpan"||value=="zigbee"||value=="wifi6"||value=="ble-airtime"||value=="lorawan-airtime"||value=="nr-slot")) radio=value;
            else if (key=="--extra") extra=number(value,0,48);
            else if (key=="--samples") samples=number(value,1,100);
            else if (key=="--seed") seed=number(value,1,2147483647);
            else if (key=="--loss-ppm") loss=number(value,0,1000000);
            else throw std::invalid_argument("unknown argument: "+arg);
        }
        if (consensus!="majority" && (outage || lifecycle)) throw std::invalid_argument("fixtures require majority");
        if (consensus=="pbft" && std::string(argv[1])=="network-evolve") throw std::invalid_argument("PBFT requires at least four validators");
        if (blockMs && meanMs) throw std::invalid_argument("choose fixed or geometric block time");
        if (tamper && replay) throw std::invalid_argument("replay requires a valid session");
    }
};
