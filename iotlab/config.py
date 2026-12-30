"""Typed, strict YAML and JSON scenario files. No arbitrary CLI passthrough."""
import argparse
import json
from pathlib import Path
from typing import Literal

import yaml
from pydantic import BaseModel, ConfigDict, Field, model_validator


class Case(BaseModel):
    model_config = ConfigDict(extra="forbid", strict=True)
    scenario: Literal["private-test-1","network-evolve","puf-test-1"]
    consensus: Literal["majority","poa","raft","pbft"] = "majority"
    signature: Literal["rsa","pss"] = "rsa"
    seed: int = Field(1, ge=1, le=2147483647)
    extra: int = Field(0, ge=0, le=48)
    samples: int = Field(1, ge=1, le=100)
    delay_ms: int = Field(2, ge=1, le=100)
    rate_mbps: int = Field(10, ge=1, le=1000)
    loss_ppm: int = Field(0, ge=0, le=1000000)
    block_ms: int = Field(0, ge=0, le=100)
    mean_block_ms: int = Field(0, ge=0, le=100)
    crypto_us: int = Field(0, ge=0, le=10000)
    tx_nj_byte: int = Field(0, ge=0, le=1000000)
    rx_nj_byte: int = Field(0, ge=0, le=1000000)
    tcp6: bool = True
    radio: Literal["local","lte","zigbee","6lowpan","wifi6","ble-airtime","lorawan-airtime","nr-slot"] = "local"
    format: Literal["raw","mqtt","coap"] = "raw"
    fixture: Literal["normal","tamper","replay","lifecycle","outage"] = "normal"
    attachments: dict[str,int] = Field(default_factory=dict, max_length=64)

    @model_validator(mode="after")
    def compatible(self):
        if self.consensus=="pbft" and self.scenario=="network-evolve":
            raise ValueError("PBFT requires at least four validators")
        if self.consensus!="majority" and self.fixture in ("lifecycle","outage"):
            raise ValueError("fixture requires majority")
        if self.block_ms and self.mean_block_ms:
            raise ValueError("choose one proposal delay")
        if self.fixture in ("outage","lifecycle"):
            if self.extra or self.attachments or self.scenario=="puf-test-1":
                raise ValueError("fixture requires original private or layered topology")
            if self.fixture=="lifecycle" and self.scenario!="private-test-1":
                raise ValueError("lifecycle requires private topology")
        first,last,parents={
            "private-test-1":(7,15,range(2,7)),
            "network-evolve":(4,11,[3,7,9]),
            "puf-test-1":(100,107,range(1,5))
        }[self.scenario]
        for key,parent in self.attachments.items():
            if key not in {str(i) for i in range(first,last+self.extra+1)} or parent not in parents:
                raise ValueError("invalid endpoint or parent")
            if self.scenario=="network-evolve" and int(key) in parents:
                raise ValueError("gateway cannot be a child endpoint")
        return self

    def command(self):
        args=["iot",self.scenario,"--format="+self.format,"--consensus="+self.consensus,"--signature="+self.signature]
        for key,value in self.model_dump().items():
            if type(value) is int:
                args.append(f"--{key.replace('_','-')}={value}")
        if self.tcp6:
            args.append("--tcp6")
        if self.radio!="local":
            args.append("--radio="+self.radio)
        if self.fixture!="normal":
            args.append("--"+self.fixture)
        return args+[f"--attach={k}:{v}" for k,v in self.attachments.items()]


def load(path):
    text=Path(path).read_text(encoding="utf8")
    return Case.model_validate(yaml.safe_load(text))


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("file",nargs="?")
    args=parser.parse_args()
    print(" ".join(load(args.file).command()) if args.file else json.dumps(Case.model_json_schema(),indent=2))
