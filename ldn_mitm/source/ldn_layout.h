/*
 * Wire layout of nn::ldn structures, shared by two binaries that must agree
 * on it:
 *
 *   - the sysmodule (ldn_mitm/source/ldn_types.hpp mirrors nn::ldn directly),
 *   - the Tesla overlay (overlay/source/monitor.cpp walks a raw ScanResp
 *     payload byte-by-byte to list rooms).
 *
 * This header is intentionally dependency-free: the overlay links libnx +
 * libtesla, not libstratosphere, so it cannot include ldn_types.hpp. Every
 * constant below is checked against offsetof()/sizeof() by static_asserts in
 * ldn_types.hpp and lan_protocol.hpp, so a divergence fails the sysmodule
 * build instead of silently mis-parsing rooms at runtime.
 */
#pragma once

/* ---- whole NetworkInfo ------------------------------------------------- */

#define LDN_NETWORK_INFO_SIZE        0x480

/* NetworkId { IntentId intentId; SessionId sessionId; } */
#define LDN_OFF_INTENT_ID            0x00
#define LDN_INTENT_ID_SIZE           0x10
#define LDN_OFF_SESSION_ID           0x10
#define LDN_SESSION_ID_SIZE          0x10
#define LDN_OFF_COMMON               0x20
#define LDN_COMMON_SIZE              0x30

/* LdnNetworkInfo starts after NetworkId + CommonNetworkInfo. */
#define LDN_OFF_LDN                  0x50

/* ---- offsets inside LdnNetworkInfo ------------------------------------- */

#define LDN_LDN_OFF_NODE_COUNT_MAX   0x16
#define LDN_LDN_OFF_NODE_COUNT       0x17
#define LDN_LDN_OFF_NODES            0x18
#define LDN_LDN_OFF_ADVERTISE_SIZE   0x21A
#define LDN_LDN_OFF_ADVERTISE_DATA   0x21C
#define LDN_ADVERTISE_DATA_MAX       384

/* ---- NodeInfo ---------------------------------------------------------- */

#define LDN_NODE_INFO_SIZE           0x40
#define LDN_NODE_OFF_IPV4            0x00
#define LDN_NODE_OFF_MAC             0x04
#define LDN_NODE_OFF_NODE_ID         0x0A
#define LDN_NODE_OFF_IS_CONNECTED    0x0B
#define LDN_NODE_OFF_USER_NAME       0x0C
#define LDN_NODE_USER_NAME_MAX       32   /* 33 bytes on the wire, incl. NUL */
#define LDN_NODE_COUNT_MAX           8

/* ---- absolute offsets (convenience for byte-wise readers) --------------- */

#define LDN_OFF_NODE_COUNT_MAX       (LDN_OFF_LDN + LDN_LDN_OFF_NODE_COUNT_MAX)    /* 0x66 */
#define LDN_OFF_NODE_COUNT           (LDN_OFF_LDN + LDN_LDN_OFF_NODE_COUNT)        /* 0x67 */
#define LDN_OFF_NODES                (LDN_OFF_LDN + LDN_LDN_OFF_NODES)             /* 0x68 */
#define LDN_OFF_ADVERTISE_SIZE       (LDN_OFF_LDN + LDN_LDN_OFF_ADVERTISE_SIZE)    /* 0x26A */
#define LDN_OFF_ADVERTISE_DATA       (LDN_OFF_LDN + LDN_LDN_OFF_ADVERTISE_DATA)    /* 0x26C */

/* Address of one field inside node `idx` of a raw NetworkInfo. */
#define LDN_NODE_OFFSET(idx, field) \
    (LDN_OFF_NODES + (idx) * LDN_NODE_INFO_SIZE + (field))

/* ---- LAN discovery packet (ldn_mitm's own framing) --------------------- */

#define LDN_DISCOVERY_PORT           11452
#define LDN_PACKET_MAGIC             0x11451400
#define LDN_PACKET_HEADER_SIZE       12
#define LDN_PKT_OFF_MAGIC            0x00
#define LDN_PKT_OFF_TYPE             0x04
#define LDN_PKT_OFF_COMPRESSED       0x05
#define LDN_PKT_OFF_LENGTH           0x06
#define LDN_PKT_OFF_DECOMP_LENGTH    0x08
#define LDN_PKT_OFF_SEQ              0x0A

/* LANPacketType values (kept in sync by a static_assert in lan_protocol.hpp). */
#define LDN_PKT_TYPE_SCAN            0
#define LDN_PKT_TYPE_SCAN_RESP       1
#define LDN_PKT_TYPE_CONNECT         2
#define LDN_PKT_TYPE_SYNC_NETWORK    3
#define LDN_PKT_TYPE_RELAY_HEARTBEAT 4
#define LDN_PKT_TYPE_RELAY_BYE       5
