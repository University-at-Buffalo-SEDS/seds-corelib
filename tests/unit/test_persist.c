/* PERSIST: two copies, newest valid wins, a torn write keeps the old value.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#include "check.h"

typedef struct {
    uint8_t mode;
    uint8_t brightness;
    uint16_t period_ms;
} setting_t;

static const seds_core_record_t k_rec = {0x554E4441U, 0x554E4442U, 3, sizeof(setting_t)};

static int slot_of(uint32_t key)
{
    for (int i = 0; i < 8; ++i)
        if (g_port_state.kv[i].present && g_port_state.kv[i].key == key) return i;
    return -1;
}

static void setup(void)
{
    fake_reset();
    fake_port_reset();
    const seds_core_port_t port = fake_port();
    seds_core_config_t cfg = SEDS_CORE_CONFIG_DEFAULT;
    cfg.declare_safety = false;
    cfg.no_batch = false;
    CHECK_EQ(seds_core_init(&port, &cfg), SEDS_CORE_OK);
}

int main(void)
{
    setup();
    setting_t s = {0}, out = {0};
    uint32_t seq = 0;
    CHECK_EQ(seds_core_record_load(&k_rec, &out, &seq), SEDS_CORE_ERR_NOT_FOUND);

    s = (setting_t){1, 50, 1000};
    CHECK_EQ(seds_core_record_store(&k_rec, &s), SEDS_CORE_OK);
    CHECK(slot_of(k_rec.key_a) >= 0);
    CHECK(slot_of(k_rec.key_b) < 0);
    CHECK_EQ(g_port_state.kv[slot_of(k_rec.key_a)].len, sizeof(setting_t) + SEDS_CORE_RECORD_OVERHEAD);
    CHECK_EQ(seds_core_record_load(&k_rec, &out, &seq), SEDS_CORE_OK);
    CHECK(memcmp(&out, &s, sizeof s) == 0);
    CHECK_EQ(seq, 1);

    /* alternate copies, sequence grows */
    for (uint8_t i = 2; i <= 5; ++i) {
        s.mode = i;
        CHECK_EQ(seds_core_record_store(&k_rec, &s), SEDS_CORE_OK);
        CHECK_EQ(seds_core_record_load(&k_rec, &out, &seq), SEDS_CORE_OK);
        CHECK_EQ(out.mode, i);
        CHECK_EQ(seq, i);
    }
    /* seq 5 is in A (odd), seq 4 in B. Tear A (the newest): B's value returns. */
    const int a = slot_of(k_rec.key_a);
    const int b = slot_of(k_rec.key_b);
    g_port_state.kv[a].data[13] ^= 0x40;
    CHECK_EQ(seds_core_record_load(&k_rec, &out, &seq), SEDS_CORE_OK);
    CHECK_EQ(out.mode, 4);
    CHECK_EQ(seq, 4);
    /* the next store overwrites the bad copy, not the good one */
    s.mode = 9;
    CHECK_EQ(seds_core_record_store(&k_rec, &s), SEDS_CORE_OK);
    CHECK_EQ(seds_core_record_load(&k_rec, &out, &seq), SEDS_CORE_OK);
    CHECK_EQ(out.mode, 9);
    CHECK_EQ(seq, 5);

    /* both bad: corrupt, out untouched */
    g_port_state.kv[a].data[0] ^= 1;
    g_port_state.kv[b].len -= 1;
    memset(&out, 0x77, sizeof out);
    CHECK_EQ(seds_core_record_load(&k_rec, &out, NULL), SEDS_CORE_ERR_CORRUPT);
    CHECK_EQ(out.mode, 0x77);

    /* another version is not valid */
    setup();
    CHECK_EQ(seds_core_record_store(&k_rec, &s), SEDS_CORE_OK);
    seds_core_record_t v4 = k_rec;
    v4.version = 4;
    CHECK_EQ(seds_core_record_load(&v4, &out, NULL), SEDS_CORE_ERR_CORRUPT);

    /* sequence wrap: serial-number order */
    setup();
    CHECK_EQ(seds_core_record_store(&k_rec, &s), SEDS_CORE_OK); /* A seq 1 */
    {
        /* rewrite A as seq 0xFFFFFFFF, then store: B gets seq 0, which is newer */
        uint8_t *d = g_port_state.kv[slot_of(k_rec.key_a)].data;
        d[8] = d[9] = d[10] = d[11] = 0xFF;
        const size_t n = sizeof(setting_t) + SEDS_CORE_RECORD_OVERHEAD;
        const uint32_t crc = seds_core_crc32_sw(0, d, n - 4);
        d[n - 4] = (uint8_t)crc;
        d[n - 3] = (uint8_t)(crc >> 8);
        d[n - 2] = (uint8_t)(crc >> 16);
        d[n - 1] = (uint8_t)(crc >> 24);
    }
    s.mode = 42;
    CHECK_EQ(seds_core_record_store(&k_rec, &s), SEDS_CORE_OK);
    CHECK_EQ(seds_core_record_load(&k_rec, &out, &seq), SEDS_CORE_OK);
    CHECK_EQ(out.mode, 42);
    CHECK_EQ(seq, 0);

    /* errors */
    g_port_state.persist_fail_get = 1;
    CHECK_EQ(seds_core_record_load(&k_rec, &out, NULL), SEDS_CORE_ERR_STORAGE);
    CHECK_EQ(seds_core_record_store(&k_rec, &s), SEDS_CORE_ERR_STORAGE);
    g_port_state.persist_fail_get = 0;
    g_port_state.persist_fail_set = 1;
    CHECK_EQ(seds_core_record_store(&k_rec, &s), SEDS_CORE_ERR_STORAGE);
    seds_core_record_t bad = k_rec;
    bad.key_b = bad.key_a;
    CHECK_EQ(seds_core_record_store(&bad, &s), SEDS_CORE_ERR_ARG);
    bad = k_rec;
    bad.size = SEDS_CORE_RECORD_MAX + 1;
    CHECK_EQ(seds_core_record_load(&bad, &out, NULL), SEDS_CORE_ERR_TOO_BIG);
    CHECK_EQ(seds_core_record_load(&k_rec, NULL, NULL), SEDS_CORE_ERR_ARG);
    CHECK_EQ(seds_core_init(NULL, NULL), SEDS_CORE_ERR_ARG); /* no configuration; port cleared */
    CHECK_EQ(seds_core_record_load(&k_rec, &out, NULL), SEDS_CORE_ERR_NOT_READY);
    TEST_MAIN_END();
}
