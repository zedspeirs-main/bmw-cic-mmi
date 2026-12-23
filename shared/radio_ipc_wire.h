#ifndef RADIO_IPC_WIRE_H
#define RADIO_IPC_WIRE_H
/* Neutral local wire contract; no implementation or radio dependency.
 * Inherited, exclusively owned AF_UNIX stream, never exposed to network.
 * Header: version, type, unsigned 16-bit big-endian payload length.
 * CONFIG provider->client once, then DATA either way. CONFIRM client->provider
 * and ACK provider->client are empty. Any other sequence terminates session.
 * CONFIG uses zero-padded terminated strings and network-order port. */
#define RADIO_IPC_VERSION 1u
#define RADIO_IPC_HEADER 4u
#define RADIO_IPC_DATA_MAX 516u
#define RADIO_IPC_CONFIG 1u
#define RADIO_IPC_DATA 2u
#define RADIO_IPC_CONFIRM 3u
#define RADIO_IPC_ACK 4u
#define RADIO_IPC_IP_OFFSET 0u
#define RADIO_IPC_IP_SIZE 16u
#define RADIO_IPC_SSID_OFFSET 16u
#define RADIO_IPC_SSID_SIZE 33u
#define RADIO_IPC_PSK_OFFSET 49u
#define RADIO_IPC_PSK_SIZE 64u
#define RADIO_IPC_BSSID_OFFSET 113u
#define RADIO_IPC_PORT_OFFSET 119u
#define RADIO_IPC_CONFIG_SIZE 121u
#endif
