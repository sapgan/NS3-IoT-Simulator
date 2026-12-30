# Sensor and payload models

Select the input link with `radio`. The native ns-3 paths include LTE/EPC,
802.11ax (one infrastructure BSS per transducer), Zigbee NWK and 6LoWPAN.
These are transducer-to-station links. Station-to-station traffic remains on
the configured IPv4/UDP or IPv6/TCP network.

Three additional **timing approximations** schedule samples through a FIFO.
They do not implement radio stacks, association, interference or retransmission.

- `lorawan-airtime` uses SF7, 125 kHz bandwidth, an explicit header, CRC,
  coding rate 4/5 and 13 bytes of overhead. It omits regional duty-cycle rules.
- `ble-airtime` assumes one LE 1M PDU with 10 bytes of overhead and 150 µs spacing.
- `nr-slot` assigns one 0.5 ms slot per sample without an NR scheduler.

The `format` option wraps plaintext before session encryption. `mqtt` models
the MQTT 3.1.1 QoS 0 PUBLISH message on topic readings. `coap` models a
non-confirmable POST to /readings. Both validate the received frame and sample.
The experiment supplies its own authenticated tunnel. It does not run a broker,
MQTT connection management, CoAP discovery or an external protocol server.
