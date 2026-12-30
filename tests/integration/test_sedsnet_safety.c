/* Integration test against the real SEDSnet host library: a type declared by
 * seds_core_declare_safety_types() is never completed, never retired from
 * its owed list by forgetting the peer, and never waits in a delta batch,
 * while an undeclared type of the same shape is (the negative controls).
 *
 *   test_sedsnet_safety           types with neutral names, so SEDSnet's
 *                                 name rules ("ABORT", "*_COMMAND") cannot
 *                                 be what protects them: only the urgent
 *                                 declaration does (works on 11.0 already)
 *   test_sedsnet_safety abort     the real ABORT name. Exits 77 (skipped)
 *                                 while SEDSnet still protects "ABORT" by
 *                                 its name (before 11.1 drops the rule).
 *
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#include <seds/corelib.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures;
#define CHECK(cond_)                                                                \
    do {                                                                            \
        if (!(cond_)) {                                                             \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond_); \
            ++g_failures;                                                           \
        }                                                                           \
    } while (0)
#define REQUIRE(cond_)                                                              \
    do {                                                                            \
        if (!(cond_)) {                                                             \
            fprintf(stderr, "%s:%d: REQUIRE failed: %s\n", __FILE__, __LINE__, #cond_); \
            exit(1);                                                                \
        }                                                                           \
    } while (0)

/* ---- two routers on one link ---- */
static uint64_t g_now = 10000U;
static uint64_t clock_ms(void *user)
{
    (void)user;
    return g_now;
}

typedef struct {
    uint8_t bytes[1024];
    size_t len;
} frame_t;
typedef struct {
    frame_t frames[256];
    size_t count;
    size_t sent_total; /* frames the router handed to this link */
    bool drop;         /* lose everything (a peer that never answers) */
} wire_t;

static wire_t g_a_to_b, g_b_to_a;

static SedsResult link_tx(const uint8_t *bytes, size_t len, void *user)
{
    wire_t *w = (wire_t *)user;
    ++w->sent_total;
    if (w->drop) return SEDS_OK;
    if (w->count == sizeof w->frames / sizeof w->frames[0] || len > sizeof w->frames[0].bytes) return SEDS_IO;
    memcpy(w->frames[w->count].bytes, bytes, len);
    w->frames[w->count].len = len;
    ++w->count;
    return SEDS_OK;
}

static int g_b_received;
static SedsResult b_handler(const SedsPacketView *pkt, void *user)
{
    (void)pkt;
    (void)user;
    ++g_b_received;
    return SEDS_OK;
}

static SedsRouter *g_a, *g_b;
static int32_t g_side_a, g_side_b;

static void deliver(wire_t *w, SedsRouter *to, int32_t side)
{
    for (size_t i = 0; i < w->count; ++i) {
        (void)seds_router_receive_packed_from_side(to, (uint32_t)side, w->frames[i].bytes, w->frames[i].len);
    }
    w->count = 0;
}

static void pump(int rounds)
{
    for (int i = 0; i < rounds; ++i) {
        g_now += 50U;
        bool queued = false;
        (void)seds_router_poll_discovery(g_a, &queued);
        (void)seds_router_poll_discovery(g_b, &queued);
        (void)seds_router_process_all_queues_with_timeout(g_a, 0);
        (void)seds_router_process_all_queues_with_timeout(g_b, 0);
        deliver(&g_a_to_b, g_b, g_side_b);
        deliver(&g_b_to_a, g_a, g_side_a);
        (void)seds_router_process_all_queues_with_timeout(g_a, 0);
        (void)seds_router_process_all_queues_with_timeout(g_b, 0);
    }
}

static void make_routers(uint32_t endpoint)
{
    const SedsLocalEndpointDesc b_eps[] = {{endpoint, b_handler, NULL, NULL}};
    g_a = seds_router_new(clock_ms, NULL, NULL, 0);
    g_b = seds_router_new(clock_ms, NULL, b_eps, 1);
    REQUIRE(g_a != NULL && g_b != NULL);
    REQUIRE(seds_router_set_sender_id(g_a, "CORE_A", 6) == SEDS_OK);
    REQUIRE(seds_router_set_sender_id(g_b, "CORE_B", 6) == SEDS_OK);
    g_side_a = seds_router_add_side_packed_profile(g_a, "link", 4, link_tx, &g_a_to_b, false,
                                                   SEDS_SIDE_TRANSPORT_PROFILE_IPV6_LIKE, 0, 0, 0);
    g_side_b = seds_router_add_side_packed_profile(g_b, "link", 4, link_tx, &g_b_to_a, false,
                                                   SEDS_SIDE_TRANSPORT_PROFILE_IPV6_LIKE, 0, 0, 0);
    REQUIRE(g_side_a >= 0 && g_side_b >= 0);
    (void)seds_router_announce_discovery(g_a);
    (void)seds_router_announce_discovery(g_b);
    pump(20);
}

/* ---- schema (synthetic) ---- */
static uint32_t identity(const char *name)
{
    uint32_t id = 0;
    REQUIRE(seds_dtype_identity(name, strlen(name), &id) == SEDS_OK);
    return id;
}

static uint32_t g_ep;

static uint32_t add_type(const char *name, uint8_t message_class, uint8_t reliable, uint8_t priority)
{
    const uint32_t id = identity(name);
    const SedsResult r = seds_dtype_register_ex(id, name, strlen(name), "corelib test", 12, true, 1, 2 /* UInt8 */,
                                                message_class, reliable, priority, &g_ep, 1);
    REQUIRE(r == SEDS_OK);
    REQUIRE(seds_dtype_exists(id));
    return id;
}

static void add_endpoint(void)
{
    const char name[] = "CORELIB_TEST_EP";
    REQUIRE(seds_endpoint_identity(name, sizeof name - 1, &g_ep) == SEDS_OK);
    REQUIRE(seds_endpoint_register_ex(g_ep, name, sizeof name - 1, "corelib test", 12, false) == SEDS_OK);
}

#ifdef SEDS_CORE_LOG_H
/* ---- LOG: SEDSnet's built-in TELEMETRY_ERROR is type 0 ---- */
static int g_err_received;
static uint32_t g_err_type;
static char g_err_text[64];
static SedsResult err_handler(const SedsPacketView *pkt, void *user)
{
    (void)user;
    ++g_err_received;
    g_err_type = pkt->ty;
    const size_t n = pkt->payload_len < sizeof g_err_text - 1U ? pkt->payload_len : sizeof g_err_text - 1U;
    memcpy(g_err_text, pkt->payload, n);
    g_err_text[n] = '\0';
    return SEDS_OK;
}

/* LOG with the defaults reaches a local TELEMETRY_ERROR handler (0.1.0
 * refused type 0 and dropped every error string). */
static void check_log_type_zero(void)
{
    printf("LOG:\n");
    CHECK((uint32_t)SEDS_DT_TELEMETRY_ERROR == 0U);
    CHECK(seds_core_config()->log_error_type == (uint32_t)SEDS_DT_TELEMETRY_ERROR);
    const SedsLocalEndpointDesc eps[] = {{SEDS_EP_TELEMETRY_ERROR, err_handler, NULL, NULL}};
    SedsRouter *r = seds_router_new(clock_ms, NULL, eps, 1);
    REQUIRE(r != NULL);
    seds_core_set_router(r);
    CHECK(seds_core_log_error(false, "corelib %d", 11) == SEDS_OK);
    (void)seds_router_process_all_queues_with_timeout(r, 0);
    CHECK(g_err_received == 1);
    CHECK(g_err_type == 0U);
    CHECK(strcmp(g_err_text, "corelib 11") == 0);
    seds_core_set_router(NULL);
    seds_router_free(r);
    printf("  an error string of type 0 reaches the TELEMETRY_ERROR handler\n");
}
#endif

/* ---- the owed list ---- */
static bool pending_row(uint32_t type, SedsReliablePendingRow *out)
{
    SedsReliablePendingRow rows[32];
    const int32_t total = seds_router_copy_reliable_pending(g_a, 0, rows, 32);
    REQUIRE(total >= 0);
    bool found = false;
    for (int32_t i = 0; i < total && i < 32; ++i) {
        if (rows[i].data_type == type) {
            if (out != NULL) *out = rows[i];
            found = true;
        }
    }
    return found;
}

static SedsReliablePendingRow send_owed(uint32_t type, uint8_t value)
{
    SedsReliablePendingRow row;
    REQUIRE(seds_router_log_bytes_ex(g_a, type, &value, 1, NULL, 0) == SEDS_OK);
    (void)seds_router_process_all_queues_with_timeout(g_a, 0);
    REQUIRE(pending_row(type, &row));
    REQUIRE(row.pending_count >= 1U);
    return row;
}

static void sink(void *ctx, const char *text, size_t len)
{
    (void)ctx;
    fwrite(text, 1, len, stdout);
}

/* Reliable frames owed to a peer that never answers (B's link drops A's frames). */
static void check_owed_list(uint32_t declared, const char *what, uint32_t plain)
{
    g_a_to_b.drop = true;

    SedsReliablePendingRow row = send_owed(declared, 1);
    CHECK(seds_router_complete_reliable(g_a, row.packet_id) == SEDS_PERMISSION_DENIED);
    CHECK(pending_row(declared, NULL));
    printf("  %s: complete_reliable refused, still owed\n", what);

    SedsReliablePendingRow prow = send_owed(plain, 2);
    CHECK(seds_router_complete_reliable(g_a, prow.packet_id) == SEDS_OK);
    CHECK(!pending_row(plain, NULL));
    printf("  undeclared control: complete_reliable completed it\n");

    prow = send_owed(plain, 3);
    const int32_t retired = seds_router_forget_peer(g_a, "CORE_B", 6);
    CHECK(retired >= 1);
    CHECK(pending_row(declared, NULL));
    CHECK(!pending_row(plain, NULL));
    printf("  forget_peer: %s still owed to the forgotten peer, the control retired (%d)\n", what, (int)retired);

    /* A few retransmit intervals later it is still owed (it retries out its
     * own span; nothing removes it early). */
    for (int i = 0; i < 3; ++i) {
        g_now += 450U;
        (void)seds_router_process_all_queues_with_timeout(g_a, 0);
    }
    CHECK(pending_row(declared, NULL));

    /* Let the peer answer again and be discovered again (forget_peer dropped
     * it): the declared frame is delivered and acknowledged. */
    g_a_to_b.drop = false;
    const int received = g_b_received;
    (void)seds_router_announce_discovery(g_a);
    (void)seds_router_announce_discovery(g_b);
    pump(40);
    CHECK(!pending_row(declared, NULL));
    CHECK(g_b_received > received);
}

static int run_neutral_names(void)
{
    add_endpoint();
    /* Data class, priority 0: neither Error class nor priority >= 128 nor a
     * protected name keeps these from being completed or batched. */
    const uint32_t stop = add_type("CORELIB_STOP", 0, 2 /* Unordered */, 0);
    const uint32_t order = add_type("CORELIB_ORDER", 0, 2, 0);
    const uint32_t plain = add_type("CORELIB_PLAIN", 0, 2, 0);
    const uint32_t urgent_u = add_type("CORELIB_URGENT_U", 0, 0 /* not reliable */, 0);
    const uint32_t data_u = add_type("CORELIB_DATA_U", 0, 0, 0);

    seds_core_port_t port = {0};
    port.log_sink = sink;
    seds_core_config_t cfg = SEDS_CORE_CONFIG_DEFAULT;
    static uint32_t ids[3];
    ids[0] = stop;
    ids[1] = order;
    ids[2] = urgent_u;
    cfg.safety = (seds_core_safety_types_t){ids, 3};
    cfg.no_batch = false; /* batching on below, to show the declared type skips it */

    /* An unknown type: refused before anything is declared. */
    static uint32_t bogus_ids[2];
    bogus_ids[0] = stop;
    bogus_ids[1] = 0x7EADBEEFU;
    seds_core_safety_types_t bogus = {bogus_ids, 2};
    CHECK(!seds_dtype_exists(0x7EADBEEFU));
    CHECK(seds_core_init(&port, NULL) == SEDS_CORE_ERR_ARG);
    CHECK(seds_core_declare_safety_types(&bogus) == SEDS_CORE_ERR_UNKNOWN_TYPE);

    REQUIRE(seds_core_init(&port, &cfg) == SEDS_CORE_OK);
    make_routers(g_ep);

    printf("delta batching:\n");
    SedsRuntimeTuningConfig tuning;
    REQUIRE(seds_get_runtime_tuning_config(&tuning) == SEDS_OK);
    tuning.batch_max_delay_ms = 1000U;
    tuning.batch_bypass_priority = 200U;
    REQUIRE(seds_set_runtime_tuning_config(&tuning) == SEDS_OK);
    pump(10);
    uint8_t v = 7;
    const size_t before = g_a_to_b.sent_total;
    REQUIRE(seds_router_log_bytes_ex(g_a, data_u, &v, 1, NULL, 0) == SEDS_OK);
    (void)seds_router_process_all_queues_with_timeout(g_a, 0);
    const int32_t waiting = seds_router_side_batch_pending(g_a, (uint32_t)g_side_a);
    if (waiting <= 0 || g_a_to_b.sent_total != before) {
        static char topo[16384];
        if (getenv("CORELIB_TEST_DEBUG") != NULL && seds_router_export_topology(g_a, topo, sizeof topo) >= 0) {
            fprintf(stderr, "router A topology: %s\n", topo);
        }
        fprintf(stderr, "batching is not active on the link (pending %d, sent %zu): cannot test it\n",
                (int)waiting, g_a_to_b.sent_total - before);
        ++g_failures;
    } else {
        printf("  undeclared control: waits in the batch (%d pending)\n", (int)waiting);
        REQUIRE(seds_router_log_bytes_ex(g_a, urgent_u, &v, 1, NULL, 0) == SEDS_OK);
        (void)seds_router_process_all_queues_with_timeout(g_a, 0);
        CHECK(g_a_to_b.sent_total > before);
        CHECK(seds_router_side_batch_pending(g_a, (uint32_t)g_side_a) == waiting);
        printf("  declared type: sent at once, the batch still waiting\n");
    }
    /* seds_core_tuning_no_batch(): nothing waits any more. */
    REQUIRE(seds_core_tuning_no_batch(true) == SEDS_CORE_OK);
    REQUIRE(seds_get_runtime_tuning_config(&tuning) == SEDS_OK);
    CHECK(tuning.batch_max_delay_ms == 0U);
    CHECK(tuning.payload_compress_threshold == SIZE_MAX);
    (void)seds_router_flush_side_batches(g_a);
    const size_t before2 = g_a_to_b.sent_total;
    REQUIRE(seds_router_log_bytes_ex(g_a, data_u, &v, 1, NULL, 0) == SEDS_OK);
    (void)seds_router_process_all_queues_with_timeout(g_a, 0);
    CHECK(g_a_to_b.sent_total > before2);
    CHECK(seds_router_side_batch_pending(g_a, (uint32_t)g_side_a) <= 0);
    printf("  after seds_core_tuning_no_batch(): the control is sent at once\n");

#ifdef SEDS_CORE_LOG_H
    check_log_type_zero();
#endif

    /* After the batching part: forget_peer() below drops what A learned
     * about B (its link capabilities among it). */
    printf("owed list:\n");
    check_owed_list(stop, "declared ABORT-role type", plain);
    check_owed_list(order, "declared command-role type", plain);

    seds_router_free(g_a);
    seds_router_free(g_b);
    return g_failures == 0 ? 0 : 1;
}

/* The real ABORT name: meaningful once SEDSnet no longer protects it by name. */
static int run_abort_name(void)
{
    add_endpoint();
    uint32_t abort_id = 0;
    uint32_t eps[4];
    SedsDataTypeInfo info;
    memset(&info, 0, sizeof info);
    if (seds_dtype_get_info_by_name("ABORT", 5, eps, 4, &info) == SEDS_OK && info.exists) {
        abort_id = info.id; /* the library's built-in schema has one: use it */
        REQUIRE(info.num_endpoints >= 1U);
        g_ep = eps[0];
    } else {
        abort_id = add_type("ABORT", 1 /* Error */, 2 /* Unordered */, 0);
    }
    const uint32_t plain = add_type("CORELIB_PLAIN", 0, 2, 0);
    make_routers(g_ep);

    g_a_to_b.drop = true;
    SedsReliablePendingRow row = send_owed(abort_id, 1);
    const SedsResult r = seds_router_complete_reliable(g_a, row.packet_id);
    if (r == SEDS_PERMISSION_DENIED) {
        printf("SKIP: this SEDSnet still protects a type by the name \"ABORT\" (removed in 11.1); "
               "the declaration is not yet the only protection. The neutral-name test covers it.\n");
        seds_router_free(g_a);
        seds_router_free(g_b);
        return 77;
    }
    CHECK(r == SEDS_OK); /* undeclared ABORT: no name rule any more */

    seds_core_port_t port = {0};
    port.log_sink = sink;
    seds_core_config_t cfg = SEDS_CORE_CONFIG_DEFAULT;
    static uint32_t abort_ids[1];
    abort_ids[0] = abort_id;
    cfg.safety = (seds_core_safety_types_t){abort_ids, 1};
    REQUIRE(seds_core_init(&port, &cfg) == SEDS_CORE_OK);
    g_a_to_b.drop = false;
    printf("owed list:\n");
    check_owed_list(abort_id, "declared ABORT", plain);
    seds_router_free(g_a);
    seds_router_free(g_b);
    return g_failures == 0 ? 0 : 1;
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "abort") == 0) return run_abort_name();
    return run_neutral_names();
}
