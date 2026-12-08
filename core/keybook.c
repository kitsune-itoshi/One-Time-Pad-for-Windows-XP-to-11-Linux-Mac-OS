#include "keybook.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void set_err(char *buf, size_t len, const char *msg) {
    if (buf && len > 0) {
        strncpy(buf, msg, len - 1);
        buf[len - 1] = '\0';
    }
}

static void get_now_timestamp(char *out, size_t len) {
    time_t t = time(NULL);
    struct tm *tm_info = localtime(&t);
    if (tm_info) {
        strftime(out, len, "%Y-%m-%d %H:%M:%S", tm_info);
    } else if (len > 1) {
        strncpy(out, "UNKNOWN", len - 1);
        out[len - 1] = '\0';
    }
}

/* 32 unambiguous uppercase alphanumeric symbols (excludes 0, O, 1, I) */
static const char g_id_alpha[32] = {
    'A','B','C','D','E','F','G','H','J','K','L','M','N','P','Q','R',
    'S','T','U','V','W','X','Y','Z','2','3','4','5','6','7','8','9'
};

static int generate_book_id(char out[KB_BOOK_ID_LEN]) {
    uint8_t d[16];
    int i;
    if (!otp_generate_random_digits(d, 15)) {
        strcpy(out, "PAD01");
        return 0;
    }
    for (i = 0; i < 5; ++i) {
        /* Combine 3 decimal digits (0..999) mod 32 via rejection-like folding */
        unsigned v = (unsigned)d[i * 3] * 100u + (unsigned)d[i * 3 + 1] * 10u + (unsigned)d[i * 3 + 2];
        out[i] = g_id_alpha[v & 31u];
    }
    out[5] = '\0';
    return 1;
}

static int ci_strcmp(const char *a, const char *b) {
    while (*a && *b) {
        int ca = toupper((unsigned char)*a);
        int cb = toupper((unsigned char)*b);
        if (ca != cb) return ca - cb;
        a++; b++;
    }
    return toupper((unsigned char)*a) - toupper((unsigned char)*b);
}

static int ensure_cap(keybook_t *kb, size_t needed) {
    if (kb->capacity >= needed) return 1;
    {
        size_t ncap = kb->capacity ? kb->capacity * 2 : 32;
        kb_entry_t *ne;
        while (ncap < needed) ncap *= 2;
        ne = (kb_entry_t *)realloc(kb->entries, ncap * sizeof(kb_entry_t));
        if (!ne) return 0;
        kb->entries = ne;
        kb->capacity = ncap;
        return 1;
    }
}

/* =========================================================================
 * Lifecycle & Status Helpers
 * ========================================================================= */

void kb_init(keybook_t *kb) {
    if (!kb) return;
    memset(kb, 0, sizeof(*kb));
}

void kb_clear(keybook_t *kb) {
    size_t i;
    if (!kb) return;
    for (i = 0; i < kb->count; ++i) {
        if (kb->entries[i].digits) {
            memset(kb->entries[i].digits, 0, kb->entries[i].digit_count);
            free(kb->entries[i].digits);
            kb->entries[i].digits = NULL;
        }
    }
    kb->count = 0;
    kb->book_id[0] = '\0';
    kb->created_at[0] = '\0';
    kb->file_path[0] = '\0';
}

void kb_free(keybook_t *kb) {
    if (!kb) return;
    kb_clear(kb);
    free(kb->entries);
    kb->entries = NULL;
    kb->capacity = 0;
}

const char *kb_status_name(kb_status_t st) {
    switch (st) {
        case KB_STATUS_AVAILABLE: return "AVAILABLE";
        case KB_STATUS_USED_TX:   return "USED_TX";
        case KB_STATUS_USED_RX:   return "USED_RX";
        case KB_STATUS_BURNED:    return "BURNED";
        default:                  return "UNKNOWN";
    }
}

int kb_can_encrypt(kb_status_t st) {
    return (st == KB_STATUS_AVAILABLE);
}

int kb_can_decrypt(kb_status_t st) {
    /* Allow decrypting with AVAILABLE or USED_RX (e.g. re-reading same message),
     * or USED_TX (verifying own message if not burned), NEVER if BURNED. */
    return (st != KB_STATUS_BURNED);
}

static kb_status_t parse_status(const char *s) {
    if (ci_strcmp(s, "AVAILABLE") == 0) return KB_STATUS_AVAILABLE;
    if (ci_strcmp(s, "USED_TX") == 0 || ci_strcmp(s, "USED") == 0) return KB_STATUS_USED_TX;
    if (ci_strcmp(s, "USED_RX") == 0) return KB_STATUS_USED_RX;
    if (ci_strcmp(s, "BURNED") == 0) return KB_STATUS_BURNED;
    return KB_STATUS_AVAILABLE;
}

/* =========================================================================
 * Bulk Generation & Slicing
 * ========================================================================= */

int kb_add_entry(keybook_t *kb, const char *key_id,
                 const uint8_t *digits, size_t digit_count,
                 kb_status_t status, const char *used_at) {
    kb_entry_t *e;
    char auto_id[KB_ID_MAX_LEN];
    int existing;

    if (!kb || !digits || digit_count == 0) return -1;
    if (kb->count >= KB_MAX_SECTIONS) return -1;

    if (!kb->book_id[0]) {
        generate_book_id(kb->book_id);
        get_now_timestamp(kb->created_at, sizeof(kb->created_at));
    }

    if (!key_id || !key_id[0]) {
        sprintf(auto_id, "%s-%04u", kb->book_id, (unsigned)(kb->count + 1));
        key_id = auto_id;
    }

    existing = kb_find_by_id(kb, key_id);
    if (existing >= 0) {
        return existing;
    }

    if (!ensure_cap(kb, kb->count + 1)) return -1;
    e = &kb->entries[kb->count];
    memset(e, 0, sizeof(*e));

    strncpy(e->id, key_id, KB_ID_MAX_LEN - 1);
    e->id[KB_ID_MAX_LEN - 1] = '\0';
    e->status = status;
    strncpy(e->used_at, (used_at && used_at[0]) ? used_at : "-", KB_TIMESTAMP_LEN - 1);
    e->used_at[KB_TIMESTAMP_LEN - 1] = '\0';

    e->digits = (uint8_t *)malloc(digit_count);
    if (!e->digits) return -1;
    memcpy(e->digits, digits, digit_count);
    e->digit_count = digit_count;

    kb->count++;
    return (int)(kb->count - 1);
}

int kb_generate_book(keybook_t *kb, size_t num_sections, size_t groups_per_section) {
    size_t i, dcount;
    uint8_t *tmp;

    if (!kb || num_sections == 0 || num_sections > KB_MAX_SECTIONS ||
        groups_per_section == 0 || groups_per_section > (OTP_MAX_DIGITS / 2)) {
        return 0;
    }

    kb_clear(kb);
    generate_book_id(kb->book_id);
    get_now_timestamp(kb->created_at, sizeof(kb->created_at));

    dcount = groups_per_section * 2;
    tmp = (uint8_t *)malloc(dcount);
    if (!tmp) return 0;

    for (i = 0; i < num_sections; ++i) {
        char id[KB_ID_MAX_LEN];
        if (!otp_generate_random_digits(tmp, dcount)) {
            memset(tmp, 0, dcount);
            free(tmp);
            kb_clear(kb);
            return 0;
        }
        sprintf(id, "%s-%04u", kb->book_id, (unsigned)(i + 1));
        if (kb_add_entry(kb, id, tmp, dcount, KB_STATUS_AVAILABLE, "-") < 0) {
            memset(tmp, 0, dcount);
            free(tmp);
            kb_clear(kb);
            return 0;
        }
    }

    memset(tmp, 0, dcount);
    free(tmp);
    return 1;
}

size_t kb_create_from_raw_digits(keybook_t *kb,
                                 const uint8_t *digits, size_t digit_count,
                                 size_t groups_per_section) {
    size_t dper, offset = 0, sec = 0;
    if (!kb || !digits || digit_count == 0 || groups_per_section == 0) return 0;

    dper = groups_per_section * 2;
    if (dper > OTP_MAX_DIGITS) dper = OTP_MAX_DIGITS;

    kb_clear(kb);
    generate_book_id(kb->book_id);
    get_now_timestamp(kb->created_at, sizeof(kb->created_at));

    while (offset < digit_count && sec < KB_MAX_SECTIONS) {
        size_t chunk = digit_count - offset;
        char id[KB_ID_MAX_LEN];
        if (chunk > dper) chunk = dper;
        /* Drop trailing single half-group if odd */
        if (chunk > 1 && (chunk & 1u)) chunk--;
        if (chunk == 0) break;

        sprintf(id, "%s-%04u", kb->book_id, (unsigned)(sec + 1));
        if (kb_add_entry(kb, id, digits + offset, chunk, KB_STATUS_AVAILABLE, "-") < 0) {
            break;
        }
        offset += chunk;
        sec++;
    }
    return sec;
}

/* =========================================================================
 * Lookup, Reuse Guard, & Burning
 * ========================================================================= */

int kb_find_by_id(const keybook_t *kb, const char *key_id) {
    size_t i;
    if (!kb || !key_id || !key_id[0]) return -1;
    for (i = 0; i < kb->count; ++i) {
        if (ci_strcmp(kb->entries[i].id, key_id) == 0) {
            return (int)i;
        }
    }
    return -1;
}

int kb_find_next_available(const keybook_t *kb, size_t min_digits) {
    size_t i;
    if (!kb) return -1;
    for (i = 0; i < kb->count; ++i) {
        if (kb->entries[i].status == KB_STATUS_AVAILABLE &&
            kb->entries[i].digit_count >= min_digits) {
            return (int)i;
        }
    }
    return -1;
}

int kb_mark_used_tx(keybook_t *kb, int index, int auto_burn_digits) {
    kb_entry_t *e;
    if (!kb || index < 0 || (size_t)index >= kb->count) return 0;
    e = &kb->entries[index];
    get_now_timestamp(e->used_at, sizeof(e->used_at));
    if (auto_burn_digits) {
        if (e->digits) memset(e->digits, 0, e->digit_count);
        e->status = KB_STATUS_BURNED;
    } else {
        e->status = KB_STATUS_USED_TX;
    }
    kb_autosave(kb);
    return 1;
}

int kb_mark_used_rx(keybook_t *kb, int index, int auto_burn_digits) {
    kb_entry_t *e;
    if (!kb || index < 0 || (size_t)index >= kb->count) return 0;
    e = &kb->entries[index];
    get_now_timestamp(e->used_at, sizeof(e->used_at));
    if (auto_burn_digits) {
        if (e->digits) memset(e->digits, 0, e->digit_count);
        e->status = KB_STATUS_BURNED;
    } else {
        e->status = KB_STATUS_USED_RX;
    }
    kb_autosave(kb);
    return 1;
}

int kb_burn_entry(keybook_t *kb, int index) {
    kb_entry_t *e;
    if (!kb || index < 0 || (size_t)index >= kb->count) return 0;
    e = &kb->entries[index];
    if (e->digits) memset(e->digits, 0, e->digit_count);
    e->status = KB_STATUS_BURNED;
    get_now_timestamp(e->used_at, sizeof(e->used_at));
    kb_autosave(kb);
    return 1;
}

void kb_count_stats(const keybook_t *kb,
                    size_t *out_avail, size_t *out_used_tx,
                    size_t *out_used_rx, size_t *out_burned) {
    size_t a = 0, tx = 0, rx = 0, b = 0, i;
    if (kb) {
        for (i = 0; i < kb->count; ++i) {
            switch (kb->entries[i].status) {
                case KB_STATUS_AVAILABLE: a++; break;
                case KB_STATUS_USED_TX:   tx++; break;
                case KB_STATUS_USED_RX:   rx++; break;
                case KB_STATUS_BURNED:    b++; break;
            }
        }
    }
    if (out_avail)   *out_avail   = a;
    if (out_used_tx) *out_used_tx = tx;
    if (out_used_rx) *out_used_rx = rx;
    if (out_burned)  *out_burned  = b;
}

/* =========================================================================
 * Persistence (.txt Key Book Format)
 * ========================================================================= */

int kb_save_file(keybook_t *kb, const char *path, int only_available_clean_copy,
                 char *err_buf, size_t err_buf_len) {
    FILE *fp;
    size_t i, written_sections = 0;
    char *grp_buf;

    if (!kb || !path || !path[0]) {
        set_err(err_buf, err_buf_len, "Invalid Key Book save path.");
        return 0;
    }

    fp = fopen(path, "wb");
    if (!fp) {
        set_err(err_buf, err_buf_len, "Could not open Key Book file for writing.");
        return 0;
    }

    for (i = 0; i < kb->count; ++i) {
        if (!only_available_clean_copy || kb->entries[i].status == KB_STATUS_AVAILABLE) {
            written_sections++;
        }
    }

    fprintf(fp, ";OTP-KEYBOOK V1\r\n");
    fprintf(fp, ";BOOK-ID: %s\r\n", kb->book_id[0] ? kb->book_id : "BOOK1");
    fprintf(fp, ";SECTIONS: %u\r\n", (unsigned)written_sections);
    fprintf(fp, ";CREATED: %s\r\n", kb->created_at[0] ? kb->created_at : "-");
    fprintf(fp, ";NOTE: NEVER REUSE A USED OR BURNED KEY SECTION.\r\n\r\n");

    grp_buf = (char *)malloc(160000);
    if (!grp_buf) {
        fclose(fp);
        set_err(err_buf, err_buf_len, "Out of memory saving Key Book.");
        return 0;
    }

    for (i = 0; i < kb->count; ++i) {
        const kb_entry_t *e = &kb->entries[i];
        if (only_available_clean_copy && e->status != KB_STATUS_AVAILABLE) {
            continue;
        }
        fprintf(fp, "[KEY %s]\r\n", e->id);
        fprintf(fp, "STATUS: %s\r\n",
                only_available_clean_copy ? "AVAILABLE" : kb_status_name(e->status));
        fprintf(fp, "USED_AT: %s\r\n",
                only_available_clean_copy ? "-" : e->used_at);
        fprintf(fp, "GROUPS: %u\r\n", (unsigned)((e->digit_count + 1) / 2));

        otp_format_groups(e->digits, e->digit_count, OTP_CB_CTFOX, OTP_ROLE_KT,
                          0, 0, "\r\n", grp_buf, 160000);
        fprintf(fp, "%s\r\n\r\n", grp_buf);
    }

    free(grp_buf);
    fclose(fp);

    if (!only_available_clean_copy) {
        strncpy(kb->file_path, path, sizeof(kb->file_path) - 1);
        kb->file_path[sizeof(kb->file_path) - 1] = '\0';
    }
    return 1;
}

int kb_autosave(keybook_t *kb) {
    if (!kb || !kb->file_path[0]) return 1;
    return kb_save_file(kb, kb->file_path, 0, NULL, 0);
}

static void trim_eol(char *s) {
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\r' || s[n - 1] == '\n' || s[n - 1] == ' ' || s[n - 1] == '\t')) {
        s[--n] = '\0';
    }
}

int kb_load_file(keybook_t *kb, const char *path,
                 char *err_buf, size_t err_buf_len) {
    FILE *fp;
    char line[512];
    int in_section = 0;
    char cur_id[KB_ID_MAX_LEN] = {0};
    kb_status_t cur_status = KB_STATUS_AVAILABLE;
    char cur_used[KB_TIMESTAMP_LEN] = "-";
    uint8_t *cur_digits;
    size_t cur_dlen = 0;

    if (!kb || !path || !path[0]) {
        set_err(err_buf, err_buf_len, "Invalid Key Book file path.");
        return 0;
    }

    fp = fopen(path, "rb");
    if (!fp) {
        set_err(err_buf, err_buf_len, "Could not open Key Book file.");
        return 0;
    }

    cur_digits = (uint8_t *)malloc(OTP_MAX_DIGITS);
    if (!cur_digits) {
        fclose(fp);
        set_err(err_buf, err_buf_len, "Out of memory loading Key Book.");
        return 0;
    }

    kb_clear(kb);

    while (fgets(line, sizeof(line), fp) != NULL) {
        char *p = line;
        trim_eol(p);
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '\0') continue;

        if (*p == ';') {
            if (strncmp(p, ";BOOK-ID:", 9) == 0) {
                char *v = p + 9;
                while (*v == ' ' || *v == '\t') v++;
                strncpy(kb->book_id, v, KB_BOOK_ID_LEN - 1);
                kb->book_id[KB_BOOK_ID_LEN - 1] = '\0';
            } else if (strncmp(p, ";CREATED:", 9) == 0) {
                char *v = p + 9;
                while (*v == ' ' || *v == '\t') v++;
                strncpy(kb->created_at, v, KB_TIMESTAMP_LEN - 1);
                kb->created_at[KB_TIMESTAMP_LEN - 1] = '\0';
            }
            continue;
        }

        if (strncmp(p, "[KEY ", 5) == 0) {
            /* Commit previous section if any */
            if (in_section && cur_dlen > 0) {
                kb_add_entry(kb, cur_id, cur_digits, cur_dlen, cur_status, cur_used);
            }
            {
                char *end = strchr(p + 5, ']');
                size_t len = end ? (size_t)(end - (p + 5)) : strlen(p + 5);
                if (len >= KB_ID_MAX_LEN) len = KB_ID_MAX_LEN - 1;
                memcpy(cur_id, p + 5, len);
                cur_id[len] = '\0';
            }
            cur_status = KB_STATUS_AVAILABLE;
            strcpy(cur_used, "-");
            cur_dlen = 0;
            in_section = 1;
            continue;
        }

        if (!in_section) continue;

        if (strncmp(p, "STATUS:", 7) == 0) {
            char *v = p + 7;
            while (*v == ' ' || *v == '\t') v++;
            cur_status = parse_status(v);
        } else if (strncmp(p, "USED_AT:", 8) == 0) {
            char *v = p + 8;
            while (*v == ' ' || *v == '\t') v++;
            strncpy(cur_used, v, KB_TIMESTAMP_LEN - 1);
            cur_used[KB_TIMESTAMP_LEN - 1] = '\0';
        } else if (strncmp(p, "GROUPS:", 7) == 0) {
            /* Informational; actual count comes from parsed digits */
        } else {
            /* Parse numeric digits on this line */
            while (*p) {
                if (*p >= '0' && *p <= '9' && cur_dlen < OTP_MAX_DIGITS) {
                    cur_digits[cur_dlen++] = (uint8_t)(*p - '0');
                }
                p++;
            }
        }
    }

    if (in_section && cur_dlen > 0) {
        kb_add_entry(kb, cur_id, cur_digits, cur_dlen, cur_status, cur_used);
    }

    memset(cur_digits, 0, OTP_MAX_DIGITS);
    free(cur_digits);
    fclose(fp);

    if (kb->count == 0) {
        set_err(err_buf, err_buf_len,
                "No [KEY ...] sections found. Use 'Split Raw Key File' for plain numeric key files.");
        return 0;
    }

    strncpy(kb->file_path, path, sizeof(kb->file_path) - 1);
    kb->file_path[sizeof(kb->file_path) - 1] = '\0';
    return 1;
}

/* =========================================================================
 * C64-Compatible Key-ID Header Helpers
 * ========================================================================= */

int kb_extract_key_id(const char *text, size_t text_len,
                      char *out_id, size_t max_id_len) {
    size_t i = 0;
    if (out_id && max_id_len > 0) out_id[0] = '\0';
    if (!text || text_len == 0) return 0;

    while (i < text_len) {
        size_t line_start = i, line_end, p;
        while (i < text_len && text[i] != '\r' && text[i] != '\n') i++;
        line_end = i;
        if (i < text_len && text[i] == '\r') i++;
        if (i < text_len && text[i] == '\n') i++;

        p = line_start;
        while (p < line_end && (text[p] == ' ' || text[p] == '\t')) p++;
        if (p < line_end && text[p] == ';') {
            /* Look for KEY-ID: or KEYID: case-insensitively */
            const char *tags[2] = { ";KEY-ID:", ";KEYID:" };
            int t;
            for (t = 0; t < 2; ++t) {
                size_t tlen = strlen(tags[t]);
                if (line_end - p >= tlen) {
                    size_t k;
                    int match = 1;
                    for (k = 0; k < tlen; ++k) {
                        if (toupper((unsigned char)text[p + k]) != tags[t][k]) {
                            match = 0; break;
                        }
                    }
                    if (match) {
                        size_t v = p + tlen;
                        size_t o = 0;
                        while (v < line_end && (text[v] == ' ' || text[v] == '\t')) v++;
                        while (v < line_end && o + 1 < max_id_len) {
                            unsigned char ch = (unsigned char)text[v++];
                            if (isalnum(ch) || ch == '-' || ch == '_') {
                                if (out_id) out_id[o] = (char)toupper(ch);
                                o++;
                            } else {
                                break;
                            }
                        }
                        if (out_id && max_id_len > 0) out_id[o] = '\0';
                        if (o > 0) return 1;
                    }
                }
            }
        }
    }
    return 0;
}

size_t kb_format_with_key_id(const uint8_t *digits, size_t digit_count,
                             otp_checkerboard_t cb, otp_role_t role,
                             const char *key_id,
                             int include_header, int include_offsets,
                             const char *line_ending,
                             char *out_buf, size_t max_buf) {
    const char *eol = line_ending ? line_ending : "\n";
    size_t prefix_len = 0;

    if (out_buf && max_buf > 0) out_buf[0] = '\0';

    /*
     * Put `;KEY-ID: <ID>` BEFORE `;CT-FOX CT` so:
     *  1. The Key ID is visibly displayed at the very top of every ciphertext & RTTY stream.
     *  2. Commodore 64 `c64_otp.bas` prints it on load, ignores its digits (leading ';'),
     *     and sees `;CT-FOX CT` as the last header line so RIGHT$(H$,2) == "CT"!
     */
    if (include_header && key_id && key_id[0]) {
        char hdr[96];
        sprintf(hdr, ";KEY-ID: %s%s", key_id, eol);
        prefix_len = strlen(hdr);
        if (out_buf && max_buf > 0) {
            size_t copy = (prefix_len < max_buf - 1) ? prefix_len : (max_buf - 1);
            memcpy(out_buf, hdr, copy);
            out_buf[copy] = '\0';
        }
    }

    return prefix_len + otp_format_groups(
        digits, digit_count, cb, role, include_header, include_offsets, eol,
        (out_buf && max_buf > prefix_len) ? (out_buf + prefix_len) : NULL,
        (max_buf > prefix_len) ? (max_buf - prefix_len) : 0);
}
