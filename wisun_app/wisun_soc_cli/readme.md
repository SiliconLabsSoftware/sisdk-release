# Wi-SUN - SoC CLI

The Wi-SUN CLI (Command-Line Interface) sample application allows developers to easily evaluate the Wi-SUN stack APIs. The Wi-SUN command-line interface provides a serial interface to a number of the Wi-SUN stack functions. For example, it can be used to connect the Wi-SUN device to a Wi-SUN border router and exchange IP packets or perform RF tests.

## Getting Started

To get started with Wi-SUN and Simplicity Studio, see [Developing with Wi-SUN](https://docs.silabs.com/wisun/latest/wisun-start/).

> NB: The Wi-SUN CLI application, as opposed to most other Wi-SUN sample applications, is not in 'auto-connect' mode by default. This means that the user has to set the network parameters and trigger the connection manually following a reset. This is visible when calling `wisun get wisun.join_state` in the console (the result will be `wisun.join_state = Disconnected (0)`). To change this behavior, use `wisun set app.autoconnect 1` followed by `wisun save` (when 'auto-connect' is active, a `Connecting...` message will be visible following a reset, with `Join_state: Select PAN...`).

This example exposes a command-line interface to interact with the Wi-SUN stack. To get started with the example, follow the steps below:

* Flash the "Wi-SUN Border Router" demonstration to a device and start the Border Router.
* Create and build the Wi-SUN CLI project.
* Flash the Wi-SUN CLI project to a second device.
* Using Simplicity Studio, open a console on the device running the Wi-SUN CLI project.

> The Wi-SUN CLI example can be used to evaluate and test the Wi-SUN stack but should not be used to create production applications (due to its large footprint related to all PHYs being allowed). Developers should implement their own C application running in the EFR32 and using the Wi-SUN stack API, starting from simpler example applications.

## Wi-SUN CLI Commands

To see the available commands, enter the following command in the console.

    wisun help

The list of available commands is output on the console with the associated help. Following is an extended description and examples of how to use each command.

| Command | Description | Example |
|---|---|---|
| wisun get \<section>.[setting] | Get a setting variable. Specifying only the section retrieves all settings of the section. | > wisun get wisun.ip_addresses<br>> wisun get wisun <br>>  wisun get wisun.join_state <br>> wisun get statistics <br>> wisun get app |
| wisun set \<section>.[setting] \<value> | Set a setting variable | > wisun set wisun.network_size test |
| wisun join_fan10 | Connect to the selected Wi-SUN FAN1.0 network | > wisun join_fan10 |
| wisun join_fan11 | Connect to the selected Wi-SUN FAN1.1 network | > wisun join_fan11 |
| wisun join_explicit | Connect to a Wi-SUN (FSK only) network using explicit channel settings| > wisun join_explicit |
| wisun join_ids | Connect to a Wi-SUN network using radio conf ids| > wisun join_ids |
| wisun join_custom_fsk | Connect to a Wi-SUN network using custom FSK PHY settings | > wisun join_custom_fsk |
| wisun join_custom_ofdm | Connect to a Wi-SUN network using custom OFDM PHY settings | > wisun join_custom_ofdm |
| wisun join_custom_oqpsk | Connect to a Wi-SUN network using custom OQPSK PHY settings | > wisun join_custom_oqpsk |
| wisun disconnect | Disconnect from the Wi-SUN network | > wisun disconnect |
| wisun mac_allow \<mac address> | Add an allowed MAC address to the access list<br>broadcast address: allow all MAC addresses<br>unique address: allow the given MAC address | > wisun mac_allow ff:ff:ff:ff:ff:ff:ff:ff<br>> wisun mac_allow ffffffffffffffff |
| wisun mac_deny \<mac address>  | Add a denied MAC address to the access list<br>broadcast address: deny all MAC addresses<br>unique address: deny the given MAC address | > wisun mac_deny 00:01:02:03:04:05:06:07<br>> wisun mac_deny 0001020304050607 |
| wisun ping \<remote address>   | Ping a remote host | > wisun ping fd00:7283:7e00:0:fd6f:d00:a8c0:20fe |
| wisun reset | Reset variables to default values | > wisun reset |
| wisun save | Save variables to NVM | > wisun save |
| wisun socket_close \<socket> | Close an open socket | > wisun socket_close 3 |
| wisun socket_list | List open sockets | > wisun socket_list |
| wisun socket_read \<socket> \<amount of bytes> | Read buffered data from a socket | > wisun socket_read 3 14 |
| wisun socket_set_option \<socket> \<option> \<option data> | Configure a socket | > wisun socket_set_option 3 SO_EVENT_MODE indication |
| wisun socket_write \<socket> \<string> | Write a string to a socket | > wisun socket_write 3 "hello world" |
| wisun socket_writeto \<socket> \<remote address> \<remote port> \<string\> | Write a string to an unconnected socket, i.e. UDP server socket | > wisun socket_writeto 3 fc00::1 5001 "hello world" |
| wisun tcp_client \<remote address> \<remote port> | Open a TCP connection to a remote host | > wisun tcp_client fd24:120b:802c:0001:705d:9179:8607:fd21 5001 |
| wisun tcp_server \<local port> | Open a TCP server port | > wisun tcp_server 5001 |
| wisun udp_client \<remote address> \<remote port> | Open a UDP connection to a remote host | > wisun udp_client fd00:6172:6d00:0:3038:5115:26:27 7 |
| wisun udp_server \<local port> | Open a UDP server port | > wisun udp_server 5001 |
| wisun socket_get_option \<socket> \<option> | Get a socket option | > wisun socket_get_option 3 SO_RCVBUF |
| wisun clear_credential_cache | Clear the wisun credential cache | > wisun clear_credential_cache |
| wisun reset_statistics | Reset the statistics | > wisun reset_statistics |
| wisun set_trace_level \<string> | Set [trace level](https://docs.silabs.com/wisun/latest/wisun-stack-api/sl-wisun-types#sl-wisun-trace-level-t) for a [trace group](https://docs.silabs.com/wisun/latest/wisun-stack-api/sl-wisun-types#sl-wisun-trace-group-t) | > wisun set_trace_level all,debug<br>[Set 64 trace groups]<br>> wisun set_trace_level 1,none;4,info<br>[Set 2 trace groups]|
| wisun set_lfn_support \<lfn_limit> | configure LFN support: <br> - [uint8] lfn_limit: Number of LFN children | > wisun set_lfn_support 3 |
| wisun set_ffn_unicast_idle_schedule \<listen_slots> \<idle_slots> | Configure the FFN unicast idle schedule before join (FFN only; requires `wisun_ffn_unicast_idle_schedule_cli`, not included in the default project); zero idle slots disables it, including while `ACTIVE` | > wisun set_ffn_unicast_idle_schedule 2 1 |
| wisun mode_switch \<mode> \<phy_mode_id> \<neighbor_mac_address> |  configure mode switch: <br> - [uint8] mode: 0=disabled, 1=enabled, 2=default <br> - [uint8] PhyModeID <br> - [string] neighbor MAC address (optional)   | > wisun mode_switch 1 84 <br> > wisun mode_switch 1 84 01:02:03:04:05:06:07:08 |
| wisun trigger \<frame type> | Trigger a transmission of a periodic frame <br> - [string] pas: PAN Advertisement Solicit, pa: PAN Advertisement, pcs: PAN Configuration Solicit, pc: PAN Configuration, dis: DODAG Information Solicitation, dio: DODAG Information Object | > wisun trigger pas |
| wisun getsockname \<socket> | Get local IP address of the socket | > wisun getsockname 3 |
| wisun getpeername \<socket> | Get peer IP address of the socket | > wisun getpeername 3 |
| wisun set_leaf \<is_leaf> | Set Leaf behavior <br> - [uint8] state: 0=disabled, 1=enabled <br> | > wisun set_leaf 1 |
| wisun set_phy_sens \<phy_mode_id> \<sensitivy> | Set the sensitivity for the given PhyModeID <br> - [uint8] PhyModeID <br> - [int16] sensitivy in dBm | > wisun set_phy_sens 1 -70 |
| wisun set_direct_connect_state \<state> \<mode> \<dc_id> | Set Direct Connect state (requires **wisun_stack_dc_server**) <br> - [uint8] state: 0=disabled, 1=enabled <br> - [uint8] mode: 0=manual (print only, user runs accept/advert commands), 1=auto (accept link and advertise DC ID) <br> - [string] dc_id (optional): DC ID (String) to advertise in auto mode; default DC_ID_DEFAULT <br> | wisun set_direct_connect_state 1 1 DC_ID_DEFAULT |
| wisun set_dc_pmk \<pmk> | Set Direct Connect PMK <br> - [string] pmk: colon-separated hex bytes | wisun set_dc_pmk 34:ba:32:26:a0:b2:ad:66:7c:9f:66:02:e5:db:75:77:dd:bd:5d:2b:34:3a:93:06:2b:90:c0:7b:e2:8e:4e:54 |
| wisun accept_direct_connect_link \<remote address> | Accept a Direct Connect link request (requires **wisun_stack_dc_server**) | wisun accept_direct_connect_link fe80::b6e3:f9ff:fec5:83df |
| wisun concurrent_detection \<state> | Configure concurrent detection <br> - [uint8] state: 0=disabled, 1=enabled <br> | > wisun concurrent_detection 1 |
| wisun reset_duty_cycle | Reset the duty cycle counters | > wisun reset_duty_cycle |
| wisun set_event_log_filter \<mac_address> \<events> | Configure event logger filters <br> - [string] neighbor MAC address - [hex] events: events from sl_wisun_types.h/sl_wisun_logger_event_frame_type_t | > wisun set_event_log_filter ff:ff:ff:ff:ff:ff:ff:ff {02} |
| wisun eventlog \<mac_address> | Read the event log for a neighbor | > wisun eventlog 00:01:02:03:04:05:06:07 |
| wisun clear_event_log_filter | Clear event logger filters | > wisun clear_event_log_filter |

## Wi-SUN Settings

The command-line interface maintains a number of settings. The Wi-SUN settings are distributed in three sections: *wisun*, *statistics*, and *app*. They can be listed by entering:

    wisun get <section name>

The Wi-SUN stack settings are listed with their current state/value. Some of them can be modified by using the following command prototype:

    wisun set <section name>.<settings name> <value>

To modify the network name the Wi-SUN device should connect to, enter:

    wisun set wisun.network_name "My Network"
Next time you issue the `wisun join_xxxxx` command, the device starts a connection process with the Wi-SUN network named "My Network".

### *wisun* Section Settings

- The settings in the *wisun* section are directly related to the Wi-SUN stack behavior. A detailed settings list can be found below.
- Writable settings are valid for all PHYs unless it is specified otherwise in the last column .

| Variable                             | R/W | Type        | Values | Description | Applies to |
|--------------------------------------|-----|-------------|--------|-------------|----------|
| wisun.network_name                   | R/W | string      | up to 31 ASCII characters. Use double quotes (") to include spaces | Name of the Wi-SUN network   |  |
| wisun.phy_config_type                | R   | string      | - FAN1.0 (0) <br> - FAN1.1 (1) <br> - explicit (2) <br> - IDs (3) | Wi-SUN PHY configuration type (depends on the `wisun join_xxxx` used) |  |
| wisun.regulatory_domain              | R/W | integer     | - WW (0): Worldwide<br> - NA (1): North America<br> - JP (2): Japan<br> - EU (3): Europe<br> - CN (4): China<br> - IN (5): India<br> - MX (6): Mexico<br> - BZ (7): Brazil<br> - AZ (8): Australia/New Zealand<br> - KR (9): South Korea<br> - PH (10): Philippines<br> - MY (11): Malaysia<br> - HK (12): Hong Kong<br> - SG (13): Singapore<br> - TH (14): Thailand<br> - VN (15): Vietnam | Regulatory domain of the Wi-SUN network | - FAN1.0 <br> - FAN1.1 |
| wisun.operating_class                | R/W | integer     | 1 to 4 | Wi-SUN FAN1.0 operating class | FAN1.0 |
| wisun.operating_mode                 | R/W | integer     | - 0x1a (1a) <br> - 0x1b (1b) <br> - 0x2a (2a) <br> - 0x2b (2b) <br> - 0x3 (3) <br> - 0x4a (4a) <br> - 0x4b (4b) <br> - 0x5 (5) | Wi-SUN FAN1.0 operating mode | FAN1.0 |
| wisun.network_size                   | R/W | integer     | - automatic (0) <br> - small (default): less than 100 nodes (1) <br> - medium: 100 to 1000 nodes (2) <br> - large: more than 1000 nodes (3) <br> - test (4) <br> - certification (6) |  Used to optimize network timings considering the number of expected nodes on the network. |  |
| wisun.tx_power                       | R/W | integer     | -45 to 20 | Maximum TX power in dBm                      |  |
| wisun.tx_power_ddbm                  | R/W | integer     | -450 to 200 | Maximum TX power in deci-dBm               |  |
| wisun.unicast_dwell_interval         | R/W | integer     | 10 to 255 | Unicast dwell interval in milliseconds       |  |
| wisun.chan_plan_id                   | R/W | integer     | - Europe: 32-37 <br> - North America: 1-5 <br> - Brazil: 1-5 <br> - Japan: 21-24 | Wi-SUN channel plan ID [uint8] | FAN1.1 |
| wisun.phy_mode_id                    | R/W | integer     | - Europe: <br> FSK without FEC: 1/3/5 <br> FSK FEC: 17/19/21 <br> OFDM: 84-86 <br> - North America: <br> FSK without FEC: 2/3/5/6/8 <br> FSK FEC: 18/19/21/22/24 <br> OFDM: 34-38 / 51-54 / 68-70 / 84-86 <br> - Brazil: <br> FSK without FEC: 2/3/5/6/8 <br> FSK FEC: 18/19/21/22/24 <OFDM> 34-38 / 51-54 / 68-70 / 84-86 <BR> - Japan: <br> FSK without FEC: 2/4/5/7/8 <br> FSK FEC: 18/20/21/23/24 <br> OFDM: 51-54 / 68-70 / 84-86 | Wi-SUN FAN1.1 PHY mode ID                                       | - FAN1.1 <br> - explicit <br> - join by IDs |
| wisun.ch0_frequency                  | R/W | integer     |  | Explicit channel plan: Central frequency of the first channel in kHz | explicit |
| wisun.channel_spacing                | R/W | integer     | Channel spacing in kHz (e.g. `200`) | Explicit channel plan: Channel spacing | explicit |
| wisun.number_of_channels             | R/W | integer     |  | Explicit channel plan: Number of channels | explicit |
| wisun.protocol_id                    | R/W | integer     |  | Radioconf protocol ID [uint16] | join by IDs |
| wisun.channel_id                     | R/W | integer     |  | Radioconf channel ID [uint16] | join by IDs |
| wisun.ip_addresses                   | R   | list of IPv6 addresses |  | List of all IP addresses assigned to the device |  |
| wisun.border_router                  | R   | list of IPv6 addresses |  | List of known IPv6 addresses of the border router | |
| wisun.parents                        | R   | list of IPv6 addresses |  | List of known IPv6 addresses of the parents |  |
| wisun.neighbors                      | R   | list of IPv6 addresses |  | List of known IPv6 addresses of the RPL neighbors  |  |
| wisun.join_state                     | R   | integer     | - Disconnected (0) <br> - Select PAN (1) <br> - Authenticate (2) <br> - Acquire PAN Config (3) <br> - Configure Routing (4) <br> - Operational (5) | Current join state in the connection process |  |
| wisun.mac_address                    | R/W | MAC address |  | MAC address to use                                       |  |
| wisun.allowed_channels               | R/W | string      |  | Allowed channel ranges (e.g. 0-54,57-60,64,67-68)        |  |
| wisun.fec                            | R/W | bool        | - disable FEC (0) <br> - enable FEC (1) | Use FEC flag | FAN1.0 |
| wisun.regulation                     | R/W | string      | - none (0) <br> - arib (1) <br> - wpc (2) <br> - etsi (3) | Regional regulation |  |
| wisun.regulation_warning_threshold   | R/W | integer     | - threshold value (0-100) <br> - disable (-1) | Transmission power warning threshold in percent (-1 to disable)|  |
| wisun.regulation_alert_threshold     | R/W | integer     | - threshold value (0-100) <br> - disable (-1) | Transmission power alert threshold in percent (-1 to disable) |  |
| wisun.device_type                    | R/W | string      | - FFN: Full Function Node (0) <br> - LFN: Limited Function Node (1) | Device type |  |
| wisun.trace_filter.000-031           | R/W | hexadecimal | (Refer to sl_wisun_types.h / `sl_wisun_trace_group_t` for a list of all 37 trace groups)| RTT Trace filter enable bitfield for first 32 groups |  |
| wisun.trace_filter.032-063           | R/W | hexadecimal | (Refer to sl_wisun_types.h / `sl_wisun_trace_group_t` for a list of all 37 trace groups)| RTT Trace filter enable bitfield for last  32 groups |  |
| wisun.lfn_profile | R/W | integer | - Test (0) <br> - Balanced (1) <br> - Eco (2) <br> - Automatic (3) | Wi-SUN LFN profile | FAN1.1 |
| wisun.rx_phy_mode_ids | R/W | integer | list of phy_mode_ids | List of PhyModeId to advertise in POM-IE | FAN1.1 |
| wisun.crc_type | R/W | integer | - no CRC (0) <br> - 2-byte CRC (1) <br> - 4-byte CRC (2) | CRC for custom FSK/OFDM/OQPSK PHY | |
| wisun.preamble_length | R/W | integer | | Preamble length in bits for custom FSK/OQPSK PHY | |
| wisun.stf_length | R/W | integer | | Short Training Field length in symbols for custom OFDM PHY | |
| wisun.async_channel_mask | R | xx:...:xx | - Not masked (0) <br> - Masked (1) | Excluded channel mask applied to async frames | |
| wisun.unicast_channel_mask | R | xx:...:xx | - Not masked (0) <br> - Masked (1) | Excluded channel mask applied to unicast frequency hopping | |
| wisun.broadcast_channel_mask | R | xx:...:xx | - Not masked (0) <br> - Masked (1) | Excluded channel mask applied to broadcast frequency hopping | |
| wisun.max_child_count | R/W | integer | 1 to 254 | Maximum number of RPL children | |
| wisun.max_neighbor_count | R/W | integer | 1 to 254 | Size of the neighbor table, including temporary entries and RPL parents | |
| wisun.max_security_neighbor_count | R/W | integer | 1 to 254 | Size of the security neighbor table | |
| wisun.preferred_pan_id | R/W | integer | 0 to 65535 | Preferred PAN ID (0xFFFF to disable) | |
| wisun.keychain | R/W | integer | - automatic (0) <br> - builtin (1) <br> - nvm (2) | Keychain to use for device credentials | |
| wisun.keychain_index | R/W | integer | 0 to 255 | Device credential index to use for built-in keychain | |
| wisun.max_hop_count | R/W | integer | 1 to 24 | Hop count after which the node automatically enables the RPL leaf mode |
| wisun.lowpan_mtu | R/W | integer |  | Maximum size of 6LoWPAN packets after which packets are fragmented |
| wisun.ipv6_mru | R/W | integer |  | Maximum size of a fragmented IPv6 packet the node is willing to accept after reassembly |
| wisun.max_edfe_fragment_count | R/W | integer | 0 - 10 | Maximum amount of 6LoWPAN/IPv6 fragments to send in a single EDFE exchange |
| wisun.socket_rx_buffer_size | R/W | integer |  | Socket receiver buffer size for ICMP echo requests |

#### Non-Standard ('explicit') Channel Plan

Configure the explicit channel plan with `wisun set` using these keys:
* `wisun.ch0_frequency`
* `wisun.channel_spacing`
* `wisun.number_of_channels`
* `wisun.allowed_channels`

and join the network using `wisun join_explicit`

### *statistics* Section Settings

The settings part of the *statistics* section are counters maintained by the Wi-SUN stack. A detailed setting list is available below.

| Variable | Read/Write | Description |
|---|---|---|
| statistics.phy | R | PHY statistics |
| statistics.mac | R | MAC statistics |
| statistics.fhss | R | Frequency hopping statistics |
| statistics.wisun | R | Wi-SUN layer statistics |
| statistics.network | R | 6LoWPAN/IP stack statistics |
| statistics.regulation | R | Regional regulation statistics and errors |
| statistics.heap | R | Memory consumption statistics |
| statistics.ffn_unicast_idle_schedule | R | Nominal idle ratio and observed radio off/on intervals |

Reading FFN unicast idle schedule metrics requires local FFN unicast idle schedule support. The stack returns `SL_STATUS_NOT_READY` until positive `ACTIVE` time has been measured since the last reset, and `SL_STATUS_NOT_AVAILABLE` for peer-only or feature-disabled providers.

The metrics accumulate only while the schedule is `ACTIVE`. They are kept when the schedule leaves `ACTIVE`, so the latest values remain readable afterwards and later `ACTIVE` time adds to them. They are cleared by `wisun reset_statistics`, or when the schedule becomes `ACTIVE` again with different listen/idle counts. `nominal_idle_ratio` is the nominal idle fraction of the schedule associated with those measurements.

Idle slots omit background unicast listening. Broadcast reception, compensation listening, ACK handling, and outgoing transmissions can still keep the radio active.

### *info* Section Settings

The settings part of the *info* section contain information about the connected Wi-SUN network. A detailed setting list is available below.

| Variable | Read/Write | Description |
|---|---|---|
| info.network | R | Wi-SUN network information |
| info.rpl | R | RPL information |

### *app* Section Settings

The settings in the *app* section relate to the application options. A detailed setting list is available below.

| Variable | R/W | Type | Values | Description |
|---|---|---|---|---|
| app.printable_data_length | R/W | integer | 0: received socket data, RF test RX packets and dropped RX frames are not printed<br>1 - 64: amount of characters per line | If enabled, received socket data, RF test RX packets and dropped RX frames are printed |
| app.printable_data_as_hex | R/W | integer | 0: print received data as ASCII<br>1: print received data as hex | Output type for received socket data, RF test RX packets and dropped RX frames |
| app.autoconnect | R/W | bool | 0: disable autoconnect<br>1: enable autoconnect | Enable or disable autoconnect [bool] |
| app.pti_state | R/W | bool | 0: disable PTI <br>1: enable PTI | Disable or enable PTI |

## *ping* Section Settings

The settings in the *ping* section relate to the ping command. A detailed setting list is available below.

| Variable | R/W | Type | Values | Description |
|---|---|---|---|---|
| ping.identifier | R/W | integer | 0 - 65535 | Identifier to aid in matching ICMPv6 Echo Requests and Replies |
| ping.sequence_number | R/W | integer | 0 - 65535 | Sequence number to aid in matching ICMPv6 Echo Requests and Replies |
| ping.packet_length | R/W | integer | 8 - 2048  | Length of ICMPv6 Echo Request packet in bytes, including the header |
| ping.pattern | R/W | string | | Repeating pattern used to fill ICMPv6 Echo Request payload |

## RF test Commands

To see the available commands, enter the following command in the console.

    rftest help

The list of available commands is output on the console with the associated help. The following is an extended description and examples of how to use each command.

**phy config type** (optional argument, default: 1 = FAN1.1): Values correspond to `sl_wisun_phy_config_type_t` in `sl_wisun_types.h`:

| Value | Description |
|---|---|
| 0 | FAN1.0 PHY configuration |
| 1 | FAN1.1 PHY configuration |
| 2 | Explicit PHY configuration |
| 3 | Explicit RAIL configuration (IDS) |
| 4 | Custom FSK PHY configuration |
| 5 | Custom OFDM PHY configuration |
| 6 | Custom OQPSK PHY configuration |

| Command | Description | Example |
|---|---|---|
| rftest start_stream \<channel ID> [phy config type] | Start an RF test stream on a specific channel | > rftest start_stream 5<br>RF Test stream started 21 |
| rftest stop_stream | Stop the RF test | > rftest stop_stream<br>RF Test stream stopped 2 |
| rftest start_tone \<channel ID> [phy config type] | Start an RF test tone on a specific channel | > rftest start_tone 5<br>RF Test tone started 21|
| rftest stop_tone | Stop RF test tone | > rftest stop_tone<br>RF Test tone stopped 2|
| rftest start_tx \<channel ID> \<count> \<data_length> \<interval> \<cca> [phy config type] | Start RF test TX: channel, packet count, data length per packet, interval (ms), CCA (0=off, else=on) | > rftest start_tx 5 10 64 100 0 |
| rftest start_rx \<channel ID> \<duration> [phy config type] | Start RF test RX on a channel for given duration (ms). Received packets are reported via SL_WISUN_LOGGER_EVENT_TYPE_RF_TEST with RSSI, metadata, and payload on the indication. | > rftest start_rx 5 5000 |
| rftest stop_rx | Stop RF test RX | > rftest stop_rx |
| rftest set_tx_power \<value> | Set Tx power for the RF test in dBm |> rftest set_tx_power 17<br>RF Test tx Power set to  17|


## RTT traces

To control RTT traces, set the trace level using `wisun set_trace_level [group_id],[trace level];`

All RTT trace groups and trace levels are listed in `sl_wisun_types.h/sl_wisun_trace_group_t`

    typedef enum {
    SL_WISUN_TRACE_GROUP_MAC     = 0,     /// Mac
    SL_WISUN_TRACE_GROUP_NW      = 1,     /// Network
    SL_WISUN_TRACE_GROUP_LLC     = 2,     /// LLC
    SL_WISUN_TRACE_GROUP_6LO     = 3,     /// 6lowpan
    SL_WISUN_TRACE_GROUP_IPV6    = 4,     /// IPV6
    . . .
    SL_WISUN_TRACE_GROUP_TXALG   = 44,    /// RFC 8415 TX algorithm
    SL_WISUN_TRACE_GROUP_WS_FSM  = 45,    /// Wi-SUN Finite state machine
    // [...] reserved for future use
    SL_WISUN_TRACE_GROUP_INT     = 63,    /// Internal usage
    SL_WISUN_TRACE_GROUP_COUNT   = 64     /// Max number of trace group in this enum
    } sl_wisun_trace_group_t;
    . . .
    typedef enum {
    /// No trace
    SL_WISUN_TRACE_LEVEL_NONE  = 0,
    /// Error only
    SL_WISUN_TRACE_LEVEL_ERROR = 1,
    /// Warning + error
    SL_WISUN_TRACE_LEVEL_WARN  = 2,
    /// Info + warning + error
    SL_WISUN_TRACE_LEVEL_INFO  = 3,
    /// Debug + info + warning + error
    SL_WISUN_TRACE_LEVEL_DEBUG = 4,
    } sl_wisun_trace_level_t;

Example: to set 'Network' to 'Debug' and 'IPV6' to 'Warning', use:

`wisun set_trace_level 1,0;4,4;` or `wisun set_trace_level 1,none;4,debug;`

## Troubleshooting

Before programming the radio board mounted on the WSTK, ensure the power supply switch is in the AEM position (right side), as shown.

![Radio Board Power Supply Switch](doc/readme_img0.png)

## Report Bugs & Get Support

You are always encouraged and welcome to ask any questions or report any issues you found to us via [Silicon Labs Community](https://community.silabs.com/s/topic/0TO1M000000qHc6WAE/wisun).
