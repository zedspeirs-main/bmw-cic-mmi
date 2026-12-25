/*
 * Minimal Bluetooth SDP server & client for Wireless CarPlay iAP2:
 *   - Server advertises accessory UUID 00000000-deca-fade-deca-deafdecacaff
 *     on RFCOMM channel BT_SDP_IAP2_SERVER_CH (19) with SPP 0x1101 + L2CAP/RFCOMM.
 *   - Client queries the iPhone's iAP2 service UUID
 *     00000000-deca-fade-deca-deafdecacafe and extracts its RFCOMM channel.
 */
#ifndef BT_SDP_H
#define BT_SDP_H

#include <stddef.h>
#include <stdint.h>

#define BT_SDP_IAP2_SERVER_CH 19u

/* Accessory UUID (00000000-deca-fade-deca-deafdecacaff) &
 * iPhone UUID    (00000000-deca-fade-deca-deafdecacafe). */
extern const uint8_t BT_UUID_IAP2_ACCESSORY[16];
extern const uint8_t BT_UUID_IAP2_IPHONE[16];

/* Handles an incoming SDP request PDU from the remote phone and writes an SDP
 * response PDU into out. Returns response length (> 0) or 0 on malformed PDU. */
size_t bt_sdp_server_handle(const uint8_t *req, size_t req_len, uint8_t *out, size_t out_cap);

/* Opt-in, single generic RFCOMM service, separate from iAP2 and Device ID.
 * UUID is in SDP (network) byte order; channel is 1..30.
 * This only constructs SDP/EIR data, not pairing or authorization. */
struct bt_sdp_service {
    uint8_t uuid[16];
    uint8_t channel;
};
int bt_sdp_service_valid(const struct bt_sdp_service *service);
size_t bt_sdp_server_handle_service(const struct bt_sdp_service *service,
                                    const uint8_t *req, size_t req_len,
                                    uint8_t *out, size_t out_cap);
/* Complete 128-bit UUID EIR element (length, type, UUID in LE wire order). */
size_t bt_sdp_service_eir(const struct bt_sdp_service *service,
                          uint8_t *out, size_t out_cap);

/* Builds an SDP ServiceSearchAttributeRequest (0x06) querying the remote phone
 * for BT_UUID_IAP2_IPHONE's ProtocolDescriptorList (0x0004). Returns PDU length. */
size_t bt_sdp_client_build_iap2_req(uint16_t tid, uint8_t *out, size_t out_cap);

/* Parses an SDP ServiceSearchAttributeResponse (0x07) and extracts the RFCOMM
 * channel (1..30) associated with Protocol UUID 0x0003.
 * Returns channel (1..30), or -1 if not found / error. */
int bt_sdp_client_parse_rfcomm_ch(const uint8_t *rsp, size_t rsp_len);

/* Generic, bounded service discovery for projection selection. A positive
 * result means the remote SDP record contains this exact service-class UUID
 * AND a valid RFCOMM descriptor. It is not device identity or authentication.
 * Build and feed are serialized by the caller. Only a positive channel is a
 * match; absence/error/partial responses must not imply another platform. */
#define BT_SDP_PROBE_MAX_BYTES 1024u
#define BT_SDP_PROBE_MAX_ROUNDS 4u
enum bt_sdp_probe_result {
    BT_SDP_PROBE_NOT_FOUND = 0,
    BT_SDP_PROBE_ERROR = -1,
    BT_SDP_PROBE_MORE = -2,
    BT_SDP_PROBE_STALE = -3
};
struct bt_sdp_probe {
    uint8_t uuid[16];
    uint8_t attributes[BT_SDP_PROBE_MAX_BYTES];
    uint8_t continuation[16];
    size_t used, continuation_len;
    uint16_t tid;
    unsigned rounds;
    int waiting, done;
};
void bt_sdp_probe_init(struct bt_sdp_probe *p, const uint8_t uuid[16]);
size_t bt_sdp_probe_build(struct bt_sdp_probe *p, uint16_t tid,
                           uint8_t *out, size_t cap);
int bt_sdp_probe_feed(struct bt_sdp_probe *p, const uint8_t *rsp, size_t len);

#endif
