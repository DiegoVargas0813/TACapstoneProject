# Debug Report – Gateway Network Troubleshooting

## 1. Incident Description

The gateway was unable to return a response to the client when forwarding requests to the authorizer.

Requests sent directly to the authorizer worked correctly, while requests sent through the gateway resulted in a timeout. Locally rejected transactions were reported to still work as expected.

The objective was to identify the cause of the communication failure and correct it without affecting existing functionality.

## 2. Reproducing the Issue

The authorizer and gateway were started using the provided simulator and project configuration.

Two tests were performed:

- Client connected directly to the authorizer on port 8583.
- Client connected through the gateway on port 8584.

The direct connection worked correctly, while the connection through the gateway failed to return a response.

During the investigation, the gateway timeout was temporarily increased to 30 seconds to allow enough time to collect diagnostic information.

## 3. Investigation Process

### Process Inspection – `ps`

The following commands were used to inspect the running processes and gateway threads:

```bash
ps -eo pid,ppid,stat,etime,args
ps -L -p 4683 -o pid,tid,stat,wchan:24,comm
```

**Findings:**

- Both the gateway and authorizer were running.
- The gateway successfully created worker threads.
- A worker thread remained waiting during the failed transaction.

This indicated that the gateway was still operational but waiting for an event.

### Socket Inspection – `ss`

```bash
ss -tanp '( sport = :8583 or dport = :8583 or sport = :8584 or dport = :8584 )'
```

**Findings:**

- Both services were listening on their expected ports.
- Both TCP connections reached the `ESTAB` state.
- No accumulated data was observed in the receiving or sending queues.

This confirmed that TCP connections were being established successfully.

### System Call Inspection – `strace`

The gateway was launched under `strace` because attaching to the running process was restricted by the Docker environment.

```bash
ISO8583_DB_PATH="$PWD/gateway/lab.sqlite" \
ISO8583_UPSTREAM_TIMEOUT_MS=30000 \
strace -f -yy -tt -T \
-e trace=network,poll,ppoll,close \
-o gateway_trace.log \
gateway/build/gateway 127.0.0.1:8584 127.0.0.1:8583
```

**Relevant output (shortened):**

```text
recvfrom(7, "\0<", 2, ...) = 2
recvfrom(7, "0800...", 60, ...) = 60
sendto(13, "\0>0800...", 62, ...) = 62
poll([{fd=13, events=POLLIN}], ...) = 0 (Timeout)
```

**Findings:**

- The gateway successfully received the client's request.
- The gateway successfully connected and sent data to the authorizer.
- The framing header changed when the message was forwarded.
- The gateway waited for a response until the timeout expired.

This suggested that the problem was related to the construction of the forwarded message.

### Network Traffic Inspection – `tcpdump`

```bash
tcpdump -i lo -nn -s 96 -w lab.pcap \
'tcp port 8583 or tcp port 8584'
```

The captured packets were inspected using:

```bash
tcpdump -nn -tttt -X -r lab.pcap
```

**Findings:**

| Property | Incoming message | Forwarded message |
|---|---|---|
| Framing header | 003C | 003E |
| Declared payload length | 60 bytes | 62 bytes |
| Actual payload length | 60 bytes | 60 bytes |
| Total frame length | 62 bytes | 62 bytes |

The capture confirmed that the gateway was sending an incorrect framing header.

The authorizer acknowledged the TCP data but did not return an ISO 8583 response. The gateway closed the connections after the timeout expired.

The capture was limited to 96 bytes per packet, which was sufficient to inspect the framing headers but not the complete message contents.

## 4. Root Cause

The issue was identified in `gateway/src/session.cpp`, inside the `prepare_upstream_frame()` function.

```cpp
std::string prepare_upstream_frame(const std::string& message) {
    const std::string_view body(message.data()+2,message.size()-2);
    return encode_frame(body,message.size());
}
```

The function correctly extracted the message payload but incorrectly used the size of the entire frame when generating the new header.

This included the two bytes belonging to the framing header itself.

As a result, the authorizer expected two additional bytes that were never sent. The gateway waited for a response while the authorizer was expected to be waiting for the remaining message bytes.

## 5. Implemented Correction

The length calculation was corrected to use only the payload size.

**Before:**

```cpp
return encode_frame(body,message.size());
```

**After:**

```cpp
return encode_frame(body,body.size());
```

This ensures that the framing header accurately represents the length of the ISO 8583 payload.

No changes were made to the simulator or the existing timeout logic.

## 6. Validation

The gateway was recompiled using:

```bash
cmake --build gateway/build -j2
```

The gateway was restarted using its normal timeout configuration, and the previously failing client test was repeated.

| Validation | Result |
|---|---|
| Gateway compilation | PASS |
| Request forwarding | PASS |
| Response received by client | PASS |
| Previously observed timeout | No longer present |
| Normal timeout configuration restored | PASS |
| Full regression testing | Pending confirmation |

The previously failing communication scenario worked successfully after the correction.

## 7. Conclusion

The incident was caused by an incorrect payload length calculation when forwarding messages to the authorizer, rather than a TCP connectivity problem.

Using process inspection, socket inspection, system call tracing, and packet capture, the issue was progressively narrowed down to a specific instruction in the gateway source code.

A one-line correction resolved the observed communication failure without requiring changes to the network configuration or authorizer.