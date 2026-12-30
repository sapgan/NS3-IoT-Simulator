#pragma once
#include "messages.h"
#include "stations.h"
#include <random>
#include "radio.h"
#include "sensor.h"
#include "options.h"
#include "metrics.h"
#include <ns3/error-model.h>
#include "payload.h"
#include "ledger.h"
#include "transport.h"
#include "blockchain.h"
#include <ns3/ipv6-address.h>
#include "auth.h"
#include <ns3/core-module.h>
#include <ns3/internet-module.h>
#include <ns3/point-to-point-module.h>
#include <set>
using namespace ns3;
using std::string;

using namespace auth;

struct Station {
    Ptr<Node> node;
    Ptr<Socket> socket;
    Ptr<PeerTransport> tcp;
    Ptr<Sensor> sensor;
    std::map<Id,std::set<int>> accepted;
    Ipv4Address address;
    Key identity = generate();
    std::map<Id,string> registry, heads, pending, sessions;
    ValidatorStation& validator() { return *node->GetObject<ValidatorStation>(); }
    std::set<Id> certified;
    std::vector<string> changes;
    std::map<Id,Key> renewal;
    std::vector<string> journal;
    std::map<std::pair<Id,string>,string> orphans;
};

struct Experiment : Topology {
    std::unique_ptr<Radio> radio;
    std::map<Id,Id> targets;
    Metrics metrics;
    Options options;
    std::mt19937 mining;
    std::map<Id,Station> nodes;
    std::map<Id,Key> trusted;
    std::set<Pair> delivered, confirmed, missing;
    std::set<Pair> readings;
    bool replay=false;
    int duplicates=0,receivedSamples=0;
    std::map<std::pair<int,int>,string> samples;
    int rejected = 0;
    int forwarded = 0;
    bool tamper;
    Key replacement;
    int denied=0;
    bool offline=false;
    int lost=0,recovered=0;

    Experiment(string mode, Options opts);

    // Signed binary frame: operation, origin, destination, subject, payload, RSA signature.
    void send(Id from, Id to, char op, Id subject, string body = {});

    void transmit(Id from,Id to,string frame);

    void wire(Id from,Id to,string frame);

    void receive(Id id, Ptr<Socket> socket);
    void handle(Id id,const string& raw);

    void process(Id id, Id from, Id who, const string& body, const string& raw);

    void enroll(Id id, Id member, const string& key);

    // Fixed or geometric proposal delay, in 1 ms bins as in the legacy validator.
    void mine(Id issuer);

    void publish(Id id);

    void propose(Id v, Id issuer, const string& block);

    void vote(Id v,Id voter,const string& digest,char phase='Y');

    void append(Id v, Id issuer, const string& block);

    std::set<Pair> absent;
    void schedule();
    void forward(Id id,const string& data);
    bool run();
};
