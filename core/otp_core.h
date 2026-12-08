#ifndef OTP_CORE_H
#define OTP_CORE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Maximum digits supported per buffer (up to 32,768 digits = 16,384 two-digit groups).
 * Note: C64 BASIC V2 supports up to 2,048 two-digit groups (4,096 digits). */
#define OTP_MAX_DIGITS  32768
#define OTP_C64_MAX_GROUPS 2048

/* Selectable encoding checkerboards */
typedef enum {
    OTP_CB_CTFOX = 0,   /* CT-FOX (20-67 fixed 2-digit, 100% C64 compatible) */
    OTP_CB_CT46  = 1,   /* CT-46 (46-symbol straddling checkerboard) */
    OTP_CB_CT37C = 2,   /* CT-37c (37-symbol straddling checkerboard) */
    OTP_CB_VIC   = 3,   /* VIC / AT ONE SIR (classic straddling checkerboard) */
    OTP_CB_COUNT = 4
} otp_checkerboard_t;

/* File role tags (matching C64 ;CT-FOX PT / CT / KT headers) */
typedef enum {
    OTP_ROLE_UNKNOWN = 0,
    OTP_ROLE_PT      = 1,
    OTP_ROLE_CT      = 2,
    OTP_ROLE_KT      = 3
} otp_role_t;

/* Metadata & reference sheet */
const char *otp_cb_name(otp_checkerboard_t cb);
const char *otp_cb_tag(otp_checkerboard_t cb);
const char *otp_cb_reference_text(otp_checkerboard_t cb);
const char *otp_role_tag(otp_role_t role);

/*
 * Encodes plain English text into decimal digits (values 0..9 in out_digits[]).
 * For CT-FOX, every character maps to an exact 2-digit code (20..67),
 * matching the Commodore 64 program bit-for-bit.
 * Returns number of digits written (or required if out_digits == NULL).
 */
size_t otp_encode_text(otp_checkerboard_t cb,
                       const char *text, size_t text_len,
                       uint8_t *out_digits, size_t max_digits);

/*
 * Decodes decimal digits (values 0..9) back into plain English text.
 * Always null-terminates out_text if max_text > 0.
 * Returns number of characters written (excluding null terminator).
 */
size_t otp_decode_digits(otp_checkerboard_t cb,
                         const uint8_t *digits, size_t digit_count,
                         char *out_text, size_t max_text);

/*
 * Non-carrying per-digit Mod-10 One-Time Pad Encryption:
 *   cipher[i] = (plain[i] + key[i]) % 10
 * Returns 1 on success, 0 if key_len < plain_len (never wraps/reuses key!).
 */
int otp_encrypt_mod10(const uint8_t *plain, size_t plain_len,
                      const uint8_t *key, size_t key_len,
                      uint8_t *out_cipher, size_t max_cipher);

/*
 * Non-carrying per-digit Mod-10 One-Time Pad Decryption:
 *   plain[i] = (cipher[i] - key[i] + 10) % 10
 * Returns 1 on success, 0 if key_len < cipher_len.
 */
int otp_decrypt_mod10(const uint8_t *cipher, size_t cipher_len,
                      const uint8_t *key, size_t key_len,
                      uint8_t *out_plain, size_t max_plain);

/*
 * Formats digits into C64-compatible SEQ / .txt file format:
 *   ;<CB_TAG> <ROLE_TAG>
 *   20 39 39 20 22 30
 *   ...
 * When line_ending is "\r\n" (Windows/RTTY), "\n" (Unix/macOS), or "\r" (C64 PETSCII).
 * If include_offsets != 0, prepends "0000: " group offsets for workbench display.
 * Returns number of bytes written (excluding null terminator).
 */
size_t otp_format_groups(const uint8_t *digits, size_t digit_count,
                         otp_checkerboard_t cb, otp_role_t role,
                         int include_header, int include_offsets,
                         const char *line_ending,
                         char *out_buf, size_t max_buf);

/*
 * Parses digits from a C64 SEQ file, workbench display text, RTTY transcript,
 * or raw user-entered numeric string.
 * - Ignores comment/header lines starting with ';' while detecting checkerboard & role.
 * - Ignores 4-digit offset prefixes like "0000:" at the start of display lines.
 * - Extracts all decimal digits '0'..'9' cleanly.
 * Returns number of digits extracted.
 */
size_t otp_parse_digits(const char *text, size_t text_len,
                        uint8_t *out_digits, size_t max_digits,
                        otp_checkerboard_t *out_detected_cb,
                        otp_role_t *out_detected_role);

/*
 * Generates cryptographically strong random decimal digits (0..9)
 * using OS CSPRNG (CryptGenRandom on Windows XP-11, /dev/urandom on POSIX/macOS)
 * with unbiased rejection sampling.
 * Returns 1 on success, 0 on entropy failure.
 */
int otp_generate_random_digits(uint8_t *out_digits, size_t count);

/*
 * Loads the exact Commodore 64 starter demo (61 two-digit groups = 122 digits):
 *   Plain English: "ATTACK AT DAWN. MEET AT DOCK 04 WITH PAD-7. VERIFY CODE 92/3."
 *   Keytext: exact 61 groups from c64_otp.bas lines 9410-9440
 *   Ciphertext: exact 61 encrypted groups matching screen_preview.png
 */
void otp_load_c64_demo(uint8_t *out_plain, size_t *out_plain_len,
                       uint8_t *out_key, size_t *out_key_len,
                       uint8_t *out_cipher, size_t *out_cipher_len);

#ifdef __cplusplus
}
#endif

#endif /* OTP_CORE_H */
