#include "../core/otp_core.h"
#include "../core/keybook.h"
#include "../core/rtty_dsp.h"
#include "../core/wav_io.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { char buf[16384]; size_t len; } rx_cap_t;
static void rx_cb(char ch, void *ud) {
    rx_cap_t *c = (rx_cap_t *)ud;
    if (c->len + 1 < sizeof(c->buf)) {
        c->buf[c->len++] = ch;
        c->buf[c->len] = '\0';
    }
}

static int test_bulk_generation_and_uniqueness(void) {
    keybook_t kb;
    size_t i, j;
    kb_init(&kb);

    if (!kb_generate_book(&kb, 100, 128)) {
        printf("[FAIL] Bulk generate 100x128 failed\n");
        return 0;
    }
    if (kb.count != 100 || kb.entries[0].digit_count != 256 || kb.entries[99].digit_count != 256) {
        printf("[FAIL] Unexpected count/length\n");
        kb_free(&kb);
        return 0;
    }
    for (i = 0; i < kb.count; ++i) {
        for (j = i + 1; j < kb.count; ++j) {
            if (strcmp(kb.entries[i].id, kb.entries[j].id) == 0) {
                printf("[FAIL] Duplicate Key ID: %s\n", kb.entries[i].id);
                kb_free(&kb);
                return 0;
            }
        }
    }
    printf("[PASS] Bulk generated 100 uniquely ID'd sections x 128 groups (Book %s: %s..%s)\n",
           kb.book_id, kb.entries[0].id, kb.entries[99].id);
    kb_free(&kb);
    return 1;
}

static int test_raw_key_slicing(void) {
    keybook_t kb;
    uint8_t raw[1000];
    size_t secs;
    kb_init(&kb);
    otp_generate_random_digits(raw, 1000);
    /* 1000 digits = 500 groups -> 64 groups/sec => 7 full + 1 partial (52 groups) = 8 sections */
    secs = kb_create_from_raw_digits(&kb, raw, 1000, 64);
    if (secs != 8 || kb.entries[0].digit_count != 128 || kb.entries[7].digit_count != 104) {
        printf("[FAIL] Raw key slicing unexpected: secs=%u\n", (unsigned)secs);
        kb_free(&kb);
        return 0;
    }
    printf("[PASS] Sliced 1000 raw custom digits into %u uniquely ID'd sections\n", (unsigned)secs);
    kb_free(&kb);
    return 1;
}

static int test_reuse_prevention_and_persistence(void) {
    keybook_t kb, loaded, partner;
    char err[256] = {0};
    size_t a, tx, rx, b, i;
    kb_init(&kb); kb_init(&loaded); kb_init(&partner);

    kb_generate_book(&kb, 10, 64);
    if (!kb_save_file(&kb, "tmp_book.txt", 0, err, sizeof(err))) {
        printf("[FAIL] Save book failed: %s\n", err);
        kb_free(&kb); return 0;
    }

    /* Use section 0 for TX (auto-saves), section 1 for RX, burn section 2 */
    kb_mark_used_tx(&kb, 0, 0);
    kb_mark_used_rx(&kb, 1, 0);
    kb_burn_entry(&kb, 2);

    if (kb_can_encrypt(kb.entries[0].status) ||
        kb_can_encrypt(kb.entries[1].status) ||
        kb_can_encrypt(kb.entries[2].status) ||
        kb_can_decrypt(kb.entries[2].status)) {
        printf("[FAIL] Anti-reuse guard failed!\n");
        kb_free(&kb); return 0;
    }

    /* Verify burned entry digits are zeroed */
    for (i = 0; i < kb.entries[2].digit_count; ++i) {
        if (kb.entries[2].digits[i] != 0) {
            printf("[FAIL] Burned key digits were not zeroed!\n");
            kb_free(&kb); return 0;
        }
    }

    /* Next available MUST skip 0, 1, 2 and return 3 */
    if (kb_find_next_available(&kb, 64) != 3) {
        printf("[FAIL] Expected next available index 3, got %d\n", kb_find_next_available(&kb, 64));
        kb_free(&kb); return 0;
    }

    /* Reload from disk (verifying auto-save persisted all statuses!) */
    if (!kb_load_file(&loaded, "tmp_book.txt", err, sizeof(err))) {
        printf("[FAIL] Reload book failed: %s\n", err);
        kb_free(&kb); return 0;
    }
    kb_count_stats(&loaded, &a, &tx, &rx, &b);
    if (a != 7 || tx != 1 || rx != 1 || b != 1) {
        printf("[FAIL] Reloaded stats mismatch: avail=%u tx=%u rx=%u burn=%u\n",
               (unsigned)a, (unsigned)tx, (unsigned)rx, (unsigned)b);
        kb_free(&kb); kb_free(&loaded); return 0;
    }

    /* Clean partner copy exports ONLY the 7 AVAILABLE sections */
    kb_save_file(&loaded, "tmp_partner.txt", 1, err, sizeof(err));
    kb_load_file(&partner, "tmp_partner.txt", err, sizeof(err));
    if (partner.count != 7 || strcmp(partner.entries[0].id, loaded.entries[3].id) != 0) {
        printf("[FAIL] Partner clean copy mismatch (count=%u)\n", (unsigned)partner.count);
        kb_free(&kb); kb_free(&loaded); kb_free(&partner); return 0;
    }

    remove("tmp_book.txt");
    remove("tmp_partner.txt");
    kb_free(&kb); kb_free(&loaded); kb_free(&partner);
    printf("[PASS] Anti-reuse locking, zero-burn, auto-save persistence, & clean partner export\n");
    return 1;
}

static int test_c64_header_and_end_to_end_partner_rtty(void) {
    keybook_t alice, bob;
    const char *msg = "RENDEZVOUS AT PIER 14. BRING RADIO SET 7B.";
    uint8_t pt[256], ct[256], rx_ct[256], rx_pt[256];
    char ct_text[4096], err[256], rx_key_id[KB_ID_MAX_LEN], decoded[256];
    int idx_a, idx_b, sr = 0;
    size_t plen, samples = 0, rx_clen;
    int16_t *pcm = NULL;
    rtty_demod_t demod;
    rx_cap_t cap;
    otp_checkerboard_t det_cb = OTP_CB_VIC;
    otp_role_t det_role = OTP_ROLE_UNKNOWN;

    kb_init(&alice); kb_init(&bob);
    kb_generate_book(&alice, 12, 128);
    kb_save_file(&alice, "tmp_alice.txt", 0, err, sizeof(err));
    /* Bob receives a copy of Alice's Key Book */
    kb_save_file(&alice, "tmp_bob.txt", 1, err, sizeof(err));
    kb_load_file(&bob, "tmp_bob.txt", err, sizeof(err));

    /* Alice encodes message and grabs next AVAILABLE key */
    plen = otp_encode_text(OTP_CB_CTFOX, msg, strlen(msg), pt, sizeof(pt));
    idx_a = kb_find_next_available(&alice, plen);
    if (idx_a != 0) return 0;

    otp_encrypt_mod10(pt, plen, alice.entries[idx_a].digits, alice.entries[idx_a].digit_count, ct, sizeof(ct));
    kb_format_with_key_id(ct, plen, OTP_CB_CTFOX, OTP_ROLE_CT, alice.entries[idx_a].id,
                          1, 0, "\r\n", ct_text, sizeof(ct_text));
    /* Alice marks key USED_TX immediately (locked from reuse!) */
    kb_mark_used_tx(&alice, idx_a, 0);

    /* Verify C64 header ordering: line 1 = ";KEY-ID: ...", line 2 = ";CT-FOX CT" */
    if (strncmp(ct_text, ";KEY-ID: ", 9) != 0 || strstr(ct_text, "\r\n;CT-FOX CT\r\n") == NULL) {
        printf("[FAIL] C64-compatible Key-ID header ordering invalid!\n");
        return 0;
    }

    /* Transmit ciphertext over 45.45 baud RTTY WAV */
    if (!wav_export_rtty("tmp_rtty_id.wav", ct_text, strlen(ct_text), 44100, 0, err, sizeof(err))) return 0;
    if (!wav_load_pcm16_mono("tmp_rtty_id.wav", &pcm, &samples, &sr, err, sizeof(err))) return 0;
    memset(&cap, 0, sizeof(cap));
    rtty_demod_init(&demod, sr, 0, 1, 0.15, rx_cb, &cap);
    rtty_demod_process(&demod, pcm, samples);
    free(pcm);
    remove("tmp_rtty_id.wav");

    /* Bob extracts visible KEY-ID from decoded RTTY text and auto-finds key in Bob's Key Book! */
    if (!kb_extract_key_id(cap.buf, cap.len, rx_key_id, sizeof(rx_key_id))) {
        printf("[FAIL] Failed to extract KEY-ID from RTTY output:\n%s\n", cap.buf);
        return 0;
    }
    idx_b = kb_find_by_id(&bob, rx_key_id);
    if (idx_b < 0) {
        printf("[FAIL] Bob could not find Key ID %s in Key Book!\n", rx_key_id);
        return 0;
    }

    rx_clen = otp_parse_digits(cap.buf, cap.len, rx_ct, sizeof(rx_ct), &det_cb, &det_role);
    if (rx_clen != plen || det_cb != OTP_CB_CTFOX || det_role != OTP_ROLE_CT) {
        printf("[FAIL] Ciphertext parse mismatch (clen=%u vs %u, role=%d)\n",
               (unsigned)rx_clen, (unsigned)plen, (int)det_role);
        return 0;
    }

    otp_decrypt_mod10(rx_ct, rx_clen, bob.entries[idx_b].digits, bob.entries[idx_b].digit_count, rx_pt, sizeof(rx_pt));
    otp_decode_digits(det_cb, rx_pt, rx_clen, decoded, sizeof(decoded));
    kb_mark_used_rx(&bob, idx_b, 0);

    if (strcmp(decoded, msg) != 0) {
        printf("[FAIL] Decoded text mismatch:\n  Exp: [%s]\n  Got: [%s]\n", msg, decoded);
        return 0;
    }

    /* Confirm Alice's next available key is now section 1 (not 0), and Bob's section 0 is USED_RX */
    if (kb_find_next_available(&alice, 64) != 1 || bob.entries[idx_b].status != KB_STATUS_USED_RX) {
        printf("[FAIL] Post-exchange key tracking states invalid!\n");
        return 0;
    }

    remove("tmp_alice.txt");
    remove("tmp_bob.txt");
    kb_free(&alice);
    kb_free(&bob);
    printf("[PASS] End-to-end Partner RTTY with visible ;KEY-ID: %s auto-lookup & anti-reuse!\n", rx_key_id);
    return 1;
}

int main(void) {
    int pass = 0, total = 4;
    pass += test_bulk_generation_and_uniqueness();
    pass += test_raw_key_slicing();
    pass += test_reuse_prevention_and_persistence();
    pass += test_c64_header_and_end_to_end_partner_rtty();
    printf("\n=== KEYBOOK + RTTY SUMMARY: %d / %d groups passed ===\n", pass, total);
    return (pass == total) ? 0 : 1;
}
