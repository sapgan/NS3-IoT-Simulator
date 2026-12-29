#pragma once
#include <charconv>
#include <stdexcept>
#include <string>
struct Options {
    std::string radio;
    bool lifecycle=false,outage=false,tcp=false,tamper=false,replay=false;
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
            if (arg=="--lifecycle") lifecycle=true;
            else if (arg=="--outage") outage=true;
            else if (arg=="--tcp6") tcp=true;
            else if (arg=="--tamper") tamper=true;
            else if (arg=="--replay") replay=true;
            else if (key=="--delay-ms") delay=number(value,1,100);
            else if (key=="--rate-mbps") rate=number(value,1,1000);
            else if (key=="--radio" && (value=="lte"||value=="6lowpan"||value=="zigbee")) radio=value;
            else if (key=="--extra") extra=number(value,0,48);
            else if (key=="--samples") samples=number(value,1,100);
            else if (key=="--seed") seed=number(value,1,2147483647);
            else if (key=="--loss-ppm") loss=number(value,0,1000000);
            else throw std::invalid_argument("unknown argument: "+arg);
        }
        if (tamper && replay) throw std::invalid_argument("replay requires a valid session");
    }
};
