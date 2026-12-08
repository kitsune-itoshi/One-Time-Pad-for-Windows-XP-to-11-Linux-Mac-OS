#ifndef KEYBOOK_H
#define KEYBOOK_H

#include <stddef.h>
#include <stdint.h>
#include "otp_core.h"

#ifdef __cplusplus
extern "C" {
#endif

#define KB_ID_MAX_LEN      32
#define KB_BOOK_ID_LEN     16
#define KB_TIMESTAMP_LEN   24
#define KB_MAX_SECTIONS    2000

typedef enum {
    KB_STATUS_AVAILABLE = 0,  /* Unused: safe for encryption or decryption */
    KB_STATUS_USED_TX   = 1,  /* Used to ENCRYPT a message: LOCKED from reuse */
    KB_STATUS_USED_RX   = 2,  /* Used to DECRYPT a message: LOCKED from TX reuse */
    KB_STATUS_BURNED    = 3   /* Permanently zeroed ('00'): LOCKED completely */
} kb_status_t;

typedef struct {
    char id[KB_ID_MAX_LEN];             /* Unique ID, e.g. "A7K9M-0001" */
    kb_status_t status;
    char used_at[KB_TIMESTAMP_LEN];     /* "YYYY-MM-DD HH:MM:SS" or "-" */
    uint8_t *digits;                    /* malloc'd digits 0..9 */
    size_t digit_count;                 /* Usually even (groups * 2) */
} kb_entry_t;

typedef struct {
    char book_id[KB_BOOK_ID_LEN];       /* e.g. "A7K9M" */
    char created_at[KB_TIMESTAMP_LEN];
    char file_path[512];                /* Backing file for auto-save, if any */
    kb_entry_t *entries;
    size_t count;
    size_t capacity;
} keybook_t;

/* Lifecycle */
void kb_init(keybook_t *kb);
void kb_free(keybook_t *kb);
void kb_clear(keybook_t *kb);

/* Status text helpers */
const char *kb_status_name(kb_status_t st);
int kb_can_encrypt(kb_status_t st);
int kb_can_decrypt(kb_status_t st);

/*
 * Generates a brand-new Key Book with a random 5-char unambiguous Book ID
 * (no 0/O/1/I) split into `num_sections` uniquely ID'd sections, each with
 * `groups_per_section` two-digit groups (= groups_per_section * 2 digits).
 * Uses OS CSPRNG with unbiased rejection sampling.
 * Returns 1 on success, 0 on error.
 */
int kb_generate_book(keybook_t *kb, size_t num_sections, size_t groups_per_section);

/*
 * Splits a large user-supplied digit stream (e.g. from an external TRNG or large
 * custom key file) into uniquely ID'd sections of `groups_per_section` groups each.
 * Returns number of sections created (0 on error).
 */
size_t kb_create_from_raw_digits(keybook_t *kb,
                                 const uint8_t *digits, size_t digit_count,
                                 size_t groups_per_section);

/*
 * Adds or updates a single key entry (e.g., when importing a key received over RTTY).
 * If an entry with `key_id` already exists, returns its index without overwriting a
 * USED/BURNED status unless force_replace != 0.
 * If `key_id` is NULL or empty, assigns a new unique ID automatically.
 * Returns entry index on success, or -1 on error.
 */
int kb_add_entry(keybook_t *kb, const char *key_id,
                 const uint8_t *digits, size_t digit_count,
                 kb_status_t status, const char *used_at);

/* Lookup & navigation */
int kb_find_by_id(const keybook_t *kb, const char *key_id);
int kb_find_next_available(const keybook_t *kb, size_t min_digits);

/* State transitions (preventing OTP key reuse!) */
int kb_mark_used_tx(keybook_t *kb, int index, int auto_burn_digits);
int kb_mark_used_rx(keybook_t *kb, int index, int auto_burn_digits);
int kb_burn_entry(keybook_t *kb, int index);

/* Summary counts */
void kb_count_stats(const keybook_t *kb,
                    size_t *out_avail, size_t *out_used_tx,
                    size_t *out_used_rx, size_t *out_burned);

/* Persistence (Human-readable plain-text .txt Key Book format) */
int kb_save_file(keybook_t *kb, const char *path, int only_available_clean_copy,
                 char *err_buf, size_t err_buf_len);
int kb_load_file(keybook_t *kb, const char *path,
                 char *err_buf, size_t err_buf_len);

/* Auto-saves to kb->file_path if a backing path is set. Returns 1 if saved or no path. */
int kb_autosave(keybook_t *kb);

/* =========================================================================
 * C64-Compatible Key-ID Header Helpers for Ciphertexts & Key Exchanges
 * ========================================================================= */

/*
 * Extracts `;KEY-ID: <ID>` from any text (C64 SEQ file, RTTY transcript,
 * or workbench edit box). Writes clean uppercase ID into out_id.
 * Returns 1 if found, 0 if not present.
 */
int kb_extract_key_id(const char *text, size_t text_len,
                      char *out_id, size_t max_id_len);

/*
 * Formats digits with optional `;KEY-ID: <id>` line BEFORE `;CT-FOX CT/KT`
 * so BOTH humans/RTTY AND Commodore 64 (`RIGHT$(H$,2)="CT"`) stay 100% happy!
 */
size_t kb_format_with_key_id(const uint8_t *digits, size_t digit_count,
                             otp_checkerboard_t cb, otp_role_t role,
                             const char *key_id,
                             int include_header, int include_offsets,
                             const char *line_ending,
                             char *out_buf, size_t max_buf);

#ifdef __cplusplus
}
#endif

#endif /* KEYBOOK_H */
