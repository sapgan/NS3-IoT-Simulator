#pragma once
#include <ns3/core-module.h>
#include <sys/resource.h>
#include <map>
#include <ctime>

struct Metrics {
    using Pair=std::pair<int,int>;
    std::map<int,double> registration,proposal;
    std::map<Pair,double> query;
    double registrationMs=0,propagationMs=0,lookupMs=0,authMs=0;
    size_t commits=0,replicas=0,lookups=0,acks=0,bytes=0,sent=0,received=0;
    double miningMs=0;
    size_t rxBytes=0;
    clock_t start=clock();
    static double now() {return ns3::Simulator::Now().GetSeconds()*1000;}
    void outbound(int from,int who,char op,size_t size) {
        bytes+=size;
        ++sent;
        if (op=='G'||op=='R') registration[who]=now();
        if (op=='Q') query[{from,who}]=now();
    }
    void inbound(int to,int from,int who,char op) {
        ++received;
        if (op=='K'||op=='N') {lookupMs+=now()-query.at({to,who}); ++lookups;}
        if (op=='A') {authMs+=now()-query.at({to,from}); ++acks;}
    }
    void commit(int member,bool local) {
        if (local) {registrationMs+=now()-registration.at(member); ++commits;}
        else {propagationMs+=now()-proposal.at(member); ++replicas;}
    }
    void report(double duration,bool ok,int txNj,int rxNj) const {
        rusage usage{};
        getrusage(RUSAGE_SELF,&usage);
        auto avg=[](double x,size_t n){return n?x/n:0.;};
        std::cout<<"METRICS {" << "\"registration_ms\":"<<avg(registrationMs,commits)
          <<",\"replica_commit_ms\":"<<avg(propagationMs,replicas)
          <<",\"lookup_ms\":"<<avg(lookupMs,lookups)<<",\"auth_ms\":"<<avg(authMs,acks)
          <<",\"commits_per_s\":"<<commits/duration<<",\"signed_bytes\":"<<bytes
          <<",\"sent\":"<<sent<<",\"received\":"<<received<<",\"frame_delivery\":"<<avg(received,sent)
          <<",\"mining_ms\":"<<avg(miningMs,commits)
          <<",\"rx_bytes\":"<<rxBytes
          <<",\"estimated_frame_energy_mj\":"<<((txNj||rxNj)?std::to_string((bytes*double(txNj)+rxBytes*double(rxNj))/1e6):"null")
          <<",\"host_cpu_s\":"<<double(clock()-start)/CLOCKS_PER_SEC
          <<",\"peak_rss_kib\":"<<usage.ru_maxrss<<",\"ok\":"<<(ok?"true":"false")<<"}\n";
    }
};
