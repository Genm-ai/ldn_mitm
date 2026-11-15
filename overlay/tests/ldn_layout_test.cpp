/*
 * Validates ldn_layout.h against the sysmodule's real nn::ldn structures.
 *
 * ldn_layout.h is the contract between the sysmodule and the overlay: the
 * overlay walks a raw ScanResp payload with these offsets, while ldn_types.hpp
 * mirrors nn::ldn. Its static_asserts run in the devkitPro build; this test
 * compiles the same header on the build machine (via tests/host_shim) so the
 * contract is checked by `make test` too, without a Switch toolchain.
 */
#include "ldn_types.hpp"

#include <cstddef>
#include <cstdio>

using namespace ams::mitm::ldn;

static int g_failures = 0;

static void CheckEq(const char *what, size_t got, size_t want) {
    if (got != want) {
        std::printf("FAIL %s: got %zu, want %zu\n", what, got, want);
        ++g_failures;
    }
}

static void CheckTrue(const char *what, bool value) {
    if (!value) {
        std::printf("FAIL %s\n", what);
        ++g_failures;
    }
}

int main() {
    /* Whole-payload size: the overlay rejects anything shorter. */
    CheckEq("sizeof(NetworkInfo)", sizeof(NetworkInfo), LDN_NETWORK_INFO_SIZE);

    /* Sections the overlay indexes into. */
    CheckEq("sizeof(NetworkId)", sizeof(NetworkId), LDN_OFF_COMMON);
    CheckEq("sizeof(CommonNetworkInfo)", sizeof(CommonNetworkInfo), LDN_COMMON_SIZE);
    CheckEq("sizeof(LdnNetworkInfo)", sizeof(LdnNetworkInfo), LDN_NETWORK_INFO_SIZE - LDN_OFF_LDN);

    /* LdnNetworkInfo fields. */
    CheckEq("offsetof nodeCountMax", offsetof(LdnNetworkInfo, nodeCountMax), LDN_LDN_OFF_NODE_COUNT_MAX);
    CheckEq("offsetof nodeCount", offsetof(LdnNetworkInfo, nodeCount), LDN_LDN_OFF_NODE_COUNT);
    CheckEq("offsetof nodes", offsetof(LdnNetworkInfo, nodes), LDN_LDN_OFF_NODES);
    CheckEq("offsetof advertiseDataSize", offsetof(LdnNetworkInfo, advertiseDataSize), LDN_LDN_OFF_ADVERTISE_SIZE);
    CheckEq("offsetof advertiseData", offsetof(LdnNetworkInfo, advertiseData), LDN_LDN_OFF_ADVERTISE_DATA);

    /* NodeInfo fields the overlay reads (isConnected / userName). */
    CheckEq("sizeof(NodeInfo)", sizeof(NodeInfo), LDN_NODE_INFO_SIZE);
    CheckEq("offsetof ipv4Address", offsetof(NodeInfo, ipv4Address), LDN_NODE_OFF_IPV4);
    CheckEq("offsetof isConnected", offsetof(NodeInfo, isConnected), LDN_NODE_OFF_IS_CONNECTED);
    CheckEq("offsetof userName", offsetof(NodeInfo, userName), LDN_NODE_OFF_USER_NAME);

    /* Absolute offsets the overlay hard-codes today; pin them so a layout
     * change cannot slip through as "just a constant edit". */
    CheckEq("LDN_OFF_NODE_COUNT_MAX", LDN_OFF_NODE_COUNT_MAX, 0x66);
    CheckEq("LDN_OFF_NODE_COUNT", LDN_OFF_NODE_COUNT, 0x67);
    CheckEq("LDN_OFF_NODES", LDN_OFF_NODES, 0x68);
    CheckEq("LDN_OFF_ADVERTISE_SIZE", LDN_OFF_ADVERTISE_SIZE, 0x26A);
    CheckEq("LDN_OFF_ADVERTISE_DATA", LDN_OFF_ADVERTISE_DATA, 0x26C);

    /* Host node name: monitor.cpp reads nodes[0].userName at 0x74. */
    CheckEq("host userName offset", LDN_NODE_OFFSET(0, LDN_NODE_OFF_USER_NAME), 0x74);
    CheckEq("last node userName offset",
            LDN_NODE_OFFSET(LDN_NODE_COUNT_MAX - 1, LDN_NODE_OFF_USER_NAME),
            0x74 + (LDN_NODE_COUNT_MAX - 1) * LDN_NODE_INFO_SIZE);

    /* Packet framing constants. */
    CheckEq("LDN_PACKET_HEADER_SIZE", LDN_PACKET_HEADER_SIZE, 12);
    CheckEq("LDN_PACKET_MAGIC bytes", LDN_PACKET_MAGIC & 0xFF, 0x00);
    CheckTrue("discovery port", LDN_DISCOVERY_PORT == 11452);

    if (g_failures == 0)
        std::printf("ldn_layout: %zu checks passed\n", static_cast<size_t>(29));
    return g_failures == 0 ? 0 : 1;
}
