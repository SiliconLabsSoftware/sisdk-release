# Connect: SoC Throughput Example

## Introduction

The Connect SoC Throughput example measures how much application data two MAC
mode devices can exchange. One device transmits for a fixed period. The other
counts the frames it receives and reports that count. The transmitter then
prints the delivery rate, the offered and received goodput, and the MAC header
overhead.

Both devices are commissioned with `emberJoinCommissioned()` and exchange
frames with `emberMacMessageSend()`.

## Prerequisites

The example runs on any EFR32 device which supports Connect. Two radio boards
are required.

Further readings:

- [Connect Online Documentation](https://docs.silabs.com/connect-stack/latest/)
- [Connect Tutorial
  Series](https://community.silabs.com/s/article/connect-tutorial-series?language=en_US)

## Prepare the Application

Open *Connect - SoC Throughput* through the Simplicity Studio project wizard.

The network parameters shared by both devices are in `config/app_config.h`:

| Setting | Default |
| --- | --- |
| PAN ID | `0x1234` |
| Transmitter short address | `0x0001` |
| Receiver short address | `0x0002` |
| Channel | `0` |
| Transmit power | `0` dBm (`0` deci-dBm) |
| Measurement period | `5` s |
| Security key | `00 01 02 03 04 05 06 07 08 09 0A 0B 0C 0D 0E 0F` |

Build the project and download the same image to both boards. Connect a
terminal to the VCOM port of each board.

## Running a Measurement

On the receiver:

```txt
> rx
Receiver commissioned, waiting for commands from transmitter...
```

On the transmitter, optionally select security, ACKs, and CSMA, then start the
measurement. A payload length of `0` uses the largest MAC payload the current
security setting allows. The length must be at least 3 bytes, which is the
data-frame header.

```txt
> tx security_enable 0
> tx ack_enable 0
> tx start_measurement 0
Transmitter commissioned
Frame length set to maximum payload (<n> bytes)
Measurement in progress...
```

The receiver prints `Measurement in progress...` when the start command
arrives. It then sends the number of accepted frames back to the transmitter
after the measurement is over.

The transmitter prints a summary like this:

```txt
************** MEASUREMENT SUMMARY ******************
Packets sent: 1200
Packets received: 1198
Packet delivery rate: 99.83%

TX goodput: 222.7 kbits/s
RX goodput: 222.3 kbits/s
Over-the-air loss: 0.4 kbits/s
Protocol overhead: 7.20%
*****************************************************
```

Goodput is `packets * payload length * 8 / measurement period`. The payload
length is the full MAC payload, including the 3-byte data header. TX goodput
uses the number of frames the transmitter handed to the MAC successfully. RX
goodput uses the number of frames the receiver accepted. If the report does not
arrive within 500 ms, the transmitter prints `Measurement report timeout` and
skips the summary.

Commands are rejected while a measurement is in progress.

## Transmitter Commands

Issue these on the transmitter before `tx start_measurement`.

### `tx security_enable <enable>`

`0` sends data frames in the clear. Any other value sets
`EMBER_OPTIONS_SECURITY_ENABLED`. Both devices import the same key from
`THROUGHPUT_CONNECT_SECURITY_KEY` at startup. Enabling security also shortens
the maximum payload.

The start-measurement command and the measurement report are always
unencrypted. The receiver uses the EUI64 in the start command to install the
transmitter's short-to-long address mapping required for secured data frames.

### `tx ack_enable <enable>`

`0` sends data frames without requesting a MAC ACK. Any other value sets
`EMBER_OPTIONS_ACK_REQUESTED` on data frames. The start command and the
measurement report always request an ACK.

A data frame is counted once on the receiver. A retransmission that carries
the same frame counter is ignored.

### `tx csma_configure <ccaThreshold> <maxCcaAttempts> <minBackoffExp> <maxBackoffExp> <ccaBackoff> <ccaDuration> <maxRetries> <csmaTimeout>`

Stores the arguments of `emberSetMacParams()`. The call is made once, at the
start of the next measurement. `maxCcaAttempts` of `0` disables CSMA.

| Argument | Unit |
| --- | --- |
| `ccaThreshold` | dBm |
| `maxCcaAttempts` | count |
| `minBackoffExp` | exponent |
| `maxBackoffExp` | exponent |
| `ccaBackoff` | µs |
| `ccaDuration` | µs |
| `maxRetries` | count |
| `csmaTimeout` | µs, `0` means no timeout |

The ACK timeout passed with these parameters is the Connect stack default,
`EMBER_MAC_ACK_TIMEOUT_MS` milliseconds.

## Report Bugs & Get Support

You are always encouraged and welcome to report any issues you found to us via
[Silicon Labs
Community](https://community.silabs.com/s/topic/0TO1M000000qHaKWAU/proprietary?language=en_US).
