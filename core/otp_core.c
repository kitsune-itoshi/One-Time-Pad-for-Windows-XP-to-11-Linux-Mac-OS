#include "otp_core.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#endif

/* =========================================================================
 * Checkerboard Metadata & Reference Sheets
 * ========================================================================= */

const char *otp_cb_name(otp_checkerboard_t cb) {
    switch (cb) {
        case OTP_CB_CTFOX: return "CT-FOX (C64 Compatible, 20-67)";
        case OTP_CB_CT46:  return "CT-46 (Straddling, 46-sym)";
        case OTP_CB_CT37C: return "CT-37c (Straddling, 37-sym)";
        case OTP_CB_VIC:   return "VIC / AT ONE SIR (Straddling)";
        default:           return "CT-FOX";
    }
}

const char *otp_cb_tag(otp_checkerboard_t cb) {
    switch (cb) {
        case OTP_CB_CTFOX: return "CT-FOX";
        case OTP_CB_CT46:  return "CT-46";
        case OTP_CB_CT37C: return "CT-37C";
        case OTP_CB_VIC:   return "VIC";
        default:           return "CT-FOX";
    }
}

const char *otp_role_tag(otp_role_t role) {
    switch (role) {
        case OTP_ROLE_PT: return "PT";
        case OTP_ROLE_CT: return "CT";
        case OTP_ROLE_KT: return "KT";
        default:          return "PT";
    }
}

const char *otp_cb_reference_text(otp_checkerboard_t cb) {
    switch (cb) {
        case OTP_CB_CTFOX:
            return
                "CT-FOX ENCODING TABLE (Fixed 2-Digit, 100% C64 Compatible)\n"
                "==========================================================\n"
                "20:A  27:H  34:O  41:V  48:,  55:)  62:4\n"
                "21:B  28:I  35:P  42:W  49:;  56:\"  63:5\n"
                "22:C  29:J  36:Q  43:X  50::  57:-  64:6\n"
                "23:D  30:K  37:R  44:Y  51:?  58:0  65:7\n"
                "24:E  31:L  38:S  45:Z  52:/  59:1  66:8\n"
                "25:F  32:M  39:T  46:SP 53:\\  60:2  67:9\n"
                "26:G  33:N  40:U  47:.  54:(  61:3\n";

        case OTP_CB_CT46:
            return
                "CT-46 STRADDLING CHECKERBOARD (46 Symbols, Prefix-Free)\n"
                "=======================================================\n"
                "    |  0   1   2   3   4   5   6   7   8   9\n"
                "----+----------------------------------------\n"
                "    |      A   E   I   N   O   R\n"
                " 7  |  B   C   D   F   G   H   J   K   L   M\n"
                " 8  |  P   Q   S   T   U   V   W   X   Y   Z\n"
                " 9  | SP   .   ,   :   ?   /   (   )   \"   -\n"
                " 0  |  0   1   2   3   4   5   6   7   8   9\n"
                "\n"
                "Top row (1-6): single digit. Rows 7,8,9,0: 2 digits.\n";

        case OTP_CB_CT37C:
            return
                "CT-37c STRADDLING CHECKERBOARD (37 Symbols, Prefix-Free)\n"
                "========================================================\n"
                "    |  0   1   2   3   4   5   6   7   8   9\n"
                "----+----------------------------------------\n"
                "    |      A   E   I   N   O   R   T\n"
                " 8  |  B   C   D   F   G   H   J   K   L   M\n"
                " 9  |  P   Q   S   U   V   W   X   Y   Z  SP\n"
                " 0  |  .   ,   :   ?   /   -   (   )  FIG  \"\n"
                "\n"
                "Digits 0-9 are enclosed by FIG (08): 08 <digits> 08.\n";

        case OTP_CB_VIC:
            return
                "VIC / AT ONE SIR STRADDLING CHECKERBOARD\n"
                "========================================\n"
                "    |  0   1   2   3   4   5   6   7   8   9\n"
                "----+----------------------------------------\n"
                "    |  A   T       O   N   E       S   I   R\n"
                " 2  |  B   C   D   F   G   H   J   K   L   M\n"
                " 6  |  P   Q   U   V   W   X   Y   Z  SP  FIG\n"
                "\n"
                "Digits 0-9 are enclosed by FIG (69) and doubled:\n"
                "e.g., 42 -> 69 44 22 69.\n";

        default:
            return "";
    }
}

/* =========================================================================
 * Table Definitions
 * ========================================================================= */

/* CT-FOX exact table (codes 20..67, matching CT-FOX.PNG and c64_otp.bas) */
static const char g_ctfox_chars[48] = {
    'A','B','C','D','E','F','G','H','I','J','K','L','M','N','O','P',
    'Q','R','S','T','U','V','W','X','Y','Z',' ','.',',',';',':','?',
    '/','\\','(',')','"','-','0','1','2','3','4','5','6','7','8','9'
};

/* CT-46 rows: top(1..6), row7(70..79), row8(80..89), row9(90..99), row0(00..09) */
static const char g_ct46_top[10]  = { 0, 'A', 'E', 'I', 'N', 'O', 'R', 0, 0, 0 };
static const char g_ct46_r7[10]   = { 'B','C','D','F','G','H','J','K','L','M' };
static const char g_ct46_r8[10]   = { 'P','Q','S','T','U','V','W','X','Y','Z' };
static const char g_ct46_r9[10]   = { ' ','.',',',':','?','/','(',')','"','-' };
static const char g_ct46_r0[10]   = { '0','1','2','3','4','5','6','7','8','9' };

/* CT-37c rows: top(1..7), row8(80..89), row9(90..99), row0(00..09, 08=FIG) */
static const char g_ct37_top[10]  = { 0, 'A', 'E', 'I', 'N', 'O', 'R', 'T', 0, 0 };
static const char g_ct37_r8[10]   = { 'B','C','D','F','G','H','J','K','L','M' };
static const char g_ct37_r9[10]   = { 'P','Q','S','U','V','W','X','Y','Z',' ' };
static const char g_ct37_r0[10]   = { '.',',',':','?','/','-','(',')', 0 ,'"' }; /* 08 = FIG */

/* VIC / AT ONE SIR rows: top(0,1,3,4,5,7,8,9), row2(20..29), row6(60..69, 68=SPC, 69=FIG) */
static const char g_vic_top[10]   = { 'A','T', 0 ,'O','N','E', 0 ,'S','I','R' };
static const char g_vic_r2[10]    = { 'B','C','D','F','G','H','J','K','L','M' };
static const char g_vic_r6[10]    = { 'P','Q','U','V','W','X','Y','Z',' ', 0  }; /* 69 = FIG */

static void push_digit(uint8_t d, uint8_t *out, size_t max_d, size_t *cnt) {
    if (out != NULL && *cnt < max_d) {
        out[*cnt] = (uint8_t)(d % 10);
    }
    (*cnt)++;
}

static void push_pair(int val, uint8_t *out, size_t max_d, size_t *cnt) {
    push_digit((uint8_t)(val / 10), out, max_d, cnt);
    push_digit((uint8_t)(val % 10), out, max_d, cnt);
}

static char upper_ascii(unsigned char uc) {
    if (uc >= 'a' && uc <= 'z') return (char)(uc - 'a' + 'A');
    if (uc == '\r' || uc == '\n' || uc == '\t') return ' ';
    return (char)uc;
}

/* =========================================================================
 * Encoder
 * ========================================================================= */

size_t otp_encode_text(otp_checkerboard_t cb,
                       const char *text, size_t text_len,
                       uint8_t *out_digits, size_t max_digits) {
    size_t i, cnt = 0;
    int in_fig = 0;

    if (!text || text_len == 0) return 0;

    for (i = 0; i < text_len; ++i) {
        char c = upper_ascii((unsigned char)text[i]);
        int k;

        /* Skip duplicate LF in CRLF so newlines become one space cleanly */
        if (text[i] == '\r' && i + 1 < text_len && text[i + 1] == '\n') {
            i++;
        }

        if (cb == OTP_CB_CTFOX) {
            for (k = 0; k < 48; ++k) {
                if (g_ctfox_chars[k] == c) {
                    push_pair(20 + k, out_digits, max_digits, &cnt);
                    break;
                }
            }
        } else if (cb == OTP_CB_CT46) {
            int found = 0;
            for (k = 1; k <= 6; ++k) {
                if (g_ct46_top[k] == c) { push_digit((uint8_t)k, out_digits, max_digits, &cnt); found = 1; break; }
            }
            if (!found) {
                for (k = 0; k < 10; ++k) {
                    if (g_ct46_r7[k] == c) { push_pair(70 + k, out_digits, max_digits, &cnt); found = 1; break; }
                    if (g_ct46_r8[k] == c) { push_pair(80 + k, out_digits, max_digits, &cnt); found = 1; break; }
                    if (g_ct46_r9[k] == c) { push_pair(90 + k, out_digits, max_digits, &cnt); found = 1; break; }
                    if (g_ct46_r0[k] == c) { push_pair(k,      out_digits, max_digits, &cnt); found = 1; break; }
                }
            }
        } else if (cb == OTP_CB_CT37C) {
            if (c >= '0' && c <= '9') {
                if (!in_fig) {
                    push_pair(8, out_digits, max_digits, &cnt); /* 08 = FIG */
                    in_fig = 1;
                }
                /* Encode each digit doubled (classic OTP error resistance? No, single digit + 08 exit is exact & compact!)
                 *Wait: in single-digit FIG mode, digit '0' followed by '8' could look like exit 08!
                 * Standard straddling checkerboard FIG mode encodes each numeric digit TRIPLE or ESCAPED, OR
                 * even cleaner & 100% unambiguous: in FIG mode, prefix each digit as 2-digit or escape '0'?
                 * Classic VIC/CT-37c trick: inside FIG mode, emit each digit TWICE (e.g. '5' -> '55', '0' -> '00')
                 * and end FIG mode with '08' (which has two DIFFERENT digits so it can NEVER collide with '00'..'99'!).
                 */
                push_digit((uint8_t)(c - '0'), out_digits, max_digits, &cnt);
                push_digit((uint8_t)(c - '0'), out_digits, max_digits, &cnt);
            } else {
                int found = 0;
                if (in_fig) {
                    push_pair(8, out_digits, max_digits, &cnt); /* 08 = exit FIG */
                    in_fig = 0;
                }
                for (k = 1; k <= 7; ++k) {
                    if (g_ct37_top[k] == c) { push_digit((uint8_t)k, out_digits, max_digits, &cnt); found = 1; break; }
                }
                if (!found) {
                    for (k = 0; k < 10; ++k) {
                        if (g_ct37_r8[k] == c) { push_pair(80 + k, out_digits, max_digits, &cnt); found = 1; break; }
                        if (g_ct37_r9[k] == c) { push_pair(90 + k, out_digits, max_digits, &cnt); found = 1; break; }
                        if (g_ct37_r0[k] == c && k != 8) { push_pair(k, out_digits, max_digits, &cnt); found = 1; break; }
                    }
                }
            }
        } else if (cb == OTP_CB_VIC) {
            if (c >= '0' && c <= '9') {
                if (!in_fig) {
                    push_pair(69, out_digits, max_digits, &cnt); /* 69 = FIG */
                    in_fig = 1;
                }
                /* Doubled digits inside FIG mode, exit with 69 (never collides with dd!) */
                push_digit((uint8_t)(c - '0'), out_digits, max_digits, &cnt);
                push_digit((uint8_t)(c - '0'), out_digits, max_digits, &cnt);
            } else {
                int found = 0;
                if (in_fig) {
                    push_pair(69, out_digits, max_digits, &cnt); /* 69 = exit FIG */
                    in_fig = 0;
                }
                for (k = 0; k < 10; ++k) {
                    if (g_vic_top[k] == c && g_vic_top[k] != 0) {
                        push_digit((uint8_t)k, out_digits, max_digits, &cnt);
                        found = 1;
                        break;
                    }
                }
                if (!found) {
                    for (k = 0; k < 10; ++k) {
                        if (g_vic_r2[k] == c) { push_pair(20 + k, out_digits, max_digits, &cnt); found = 1; break; }
                        if (g_vic_r6[k] == c && k != 9) { push_pair(60 + k, out_digits, max_digits, &cnt); found = 1; break; }
                    }
                }
            }
        }
    }

    if (in_fig) {
        if (cb == OTP_CB_CT37C) push_pair(8, out_digits, max_digits, &cnt);
        if (cb == OTP_CB_VIC)   push_pair(69, out_digits, max_digits, &cnt);
    }

    return cnt;
}

/* =========================================================================
 * Decoder
 * ========================================================================= */

static void push_char(char ch, char *out, size_t max_t, size_t *cnt) {
    if (out != NULL && *cnt + 1 < max_t) {
        out[*cnt] = ch;
    }
    (*cnt)++;
}

size_t otp_decode_digits(otp_checkerboard_t cb,
                         const uint8_t *digits, size_t digit_count,
                         char *out_text, size_t max_text) {
    size_t i = 0, cnt = 0;
    int in_fig = 0;

    if (out_text && max_text > 0) out_text[0] = '\0';
    if (!digits || digit_count == 0) return 0;

    if (cb == OTP_CB_CTFOX) {
        while (i + 1 < digit_count) {
            int val = (int)digits[i] * 10 + (int)digits[i + 1];
            i += 2;
            if (val >= 20 && val <= 67) {
                push_char(g_ctfox_chars[val - 20], out_text, max_text, &cnt);
            } else {
                push_char('?', out_text, max_text, &cnt);
            }
        }
    } else if (cb == OTP_CB_CT46) {
        while (i < digit_count) {
            uint8_t d1 = digits[i++];
            if (d1 >= 1 && d1 <= 6) {
                push_char(g_ct46_top[d1], out_text, max_text, &cnt);
            } else if (i < digit_count) {
                uint8_t d2 = digits[i++];
                if (d1 == 7)      push_char(g_ct46_r7[d2], out_text, max_text, &cnt);
                else if (d1 == 8) push_char(g_ct46_r8[d2], out_text, max_text, &cnt);
                else if (d1 == 9) push_char(g_ct46_r9[d2], out_text, max_text, &cnt);
                else if (d1 == 0) push_char(g_ct46_r0[d2], out_text, max_text, &cnt);
                else              push_char('?', out_text, max_text, &cnt);
            }
        }
    } else if (cb == OTP_CB_CT37C) {
        while (i < digit_count) {
            if (in_fig) {
                if (i + 1 >= digit_count) break;
                {
                    uint8_t d1 = digits[i++];
                    uint8_t d2 = digits[i++];
                    if (d1 == 0 && d2 == 8) {
                        in_fig = 0;
                    } else if (d1 == d2) {
                        push_char((char)('0' + d1), out_text, max_text, &cnt);
                    } else {
                        push_char('?', out_text, max_text, &cnt);
                    }
                }
            } else {
                uint8_t d1 = digits[i++];
                if (d1 >= 1 && d1 <= 7) {
                    push_char(g_ct37_top[d1], out_text, max_text, &cnt);
                } else if (i < digit_count) {
                    uint8_t d2 = digits[i++];
                    if (d1 == 8) {
                        push_char(g_ct37_r8[d2], out_text, max_text, &cnt);
                    } else if (d1 == 9) {
                        push_char(g_ct37_r9[d2], out_text, max_text, &cnt);
                    } else if (d1 == 0) {
                        if (d2 == 8) in_fig = 1;
                        else push_char(g_ct37_r0[d2], out_text, max_text, &cnt);
                    }
                }
            }
        }
    } else if (cb == OTP_CB_VIC) {
        while (i < digit_count) {
            if (in_fig) {
                if (i + 1 >= digit_count) break;
                {
                    uint8_t d1 = digits[i++];
                    uint8_t d2 = digits[i++];
                    if (d1 == 6 && d2 == 9) {
                        in_fig = 0;
                    } else if (d1 == d2) {
                        push_char((char)('0' + d1), out_text, max_text, &cnt);
                    } else {
                        push_char('?', out_text, max_text, &cnt);
                    }
                }
            } else {
                uint8_t d1 = digits[i++];
                if (d1 != 2 && d1 != 6) {
                    push_char(g_vic_top[d1], out_text, max_text, &cnt);
                } else if (i < digit_count) {
                    uint8_t d2 = digits[i++];
                    if (d1 == 2) {
                        push_char(g_vic_r2[d2], out_text, max_text, &cnt);
                    } else if (d1 == 6) {
                        if (d2 == 9) in_fig = 1;
                        else push_char(g_vic_r6[d2], out_text, max_text, &cnt);
                    }
                }
            }
        }
    }

    if (out_text && max_text > 0) {
        size_t term = (cnt < max_text) ? cnt : (max_text - 1);
        out_text[term] = '\0';
    }
    return cnt;
}

/* =========================================================================
 * Non-Carrying Per-Digit Mod-10 Arithmetic (Identical to C64 OTP)
 * ========================================================================= */

int otp_encrypt_mod10(const uint8_t *plain, size_t plain_len,
                      const uint8_t *key, size_t key_len,
                      uint8_t *out_cipher, size_t max_cipher) {
    size_t i;
    if (!plain || !key || !out_cipher) return 0;
    if (plain_len == 0 || key_len < plain_len || max_cipher < plain_len) return 0;

    for (i = 0; i < plain_len; ++i) {
        int v = (int)(plain[i] % 10) + (int)(key[i] % 10);
        if (v >= 10) v -= 10;
        out_cipher[i] = (uint8_t)v;
    }
    return 1;
}

int otp_decrypt_mod10(const uint8_t *cipher, size_t cipher_len,
                      const uint8_t *key, size_t key_len,
                      uint8_t *out_plain, size_t max_plain) {
    size_t i;
    if (!cipher || !key || !out_plain) return 0;
    if (cipher_len == 0 || key_len < cipher_len || max_plain < cipher_len) return 0;

    for (i = 0; i < cipher_len; ++i) {
        int v = (int)(cipher[i] % 10) - (int)(key[i] % 10);
        if (v < 0) v += 10;
        out_plain[i] = (uint8_t)v;
    }
    return 1;
}

/* =========================================================================
 * C64 SEQ / Workbench Group Formatter & Parser
 * ========================================================================= */

static void append_str(char *out, size_t max_b, size_t *pos, const char *s) {
    while (*s) {
        if (out && *pos + 1 < max_b) {
            out[*pos] = *s;
        }
        (*pos)++;
        s++;
    }
}

size_t otp_format_groups(const uint8_t *digits, size_t digit_count,
                         otp_checkerboard_t cb, otp_role_t role,
                         int include_header, int include_offsets,
                         const char *line_ending,
                         char *out_buf, size_t max_buf) {
    size_t pos = 0;
    size_t i;
    const char *eol = line_ending ? line_ending : "\n";
    char tmp[32];

    if (out_buf && max_buf > 0) out_buf[0] = '\0';

    if (include_header) {
        sprintf(tmp, ";%s %s", otp_cb_tag(cb), otp_role_tag(role));
        append_str(out_buf, max_buf, &pos, tmp);
        append_str(out_buf, max_buf, &pos, eol);
    }

    /* 6 two-digit groups (= 12 digits) per line, matching c64_otp.bas */
    for (i = 0; i < digit_count; i += 12) {
        size_t g;
        if (include_offsets) {
            sprintf(tmp, "%04u: ", (unsigned)(i / 2));
            append_str(out_buf, max_buf, &pos, tmp);
        }
        for (g = 0; g < 6; ++g) {
            size_t idx = i + g * 2;
            if (idx >= digit_count) break;
            if (g > 0) append_str(out_buf, max_buf, &pos, " ");
            if (idx + 1 < digit_count) {
                tmp[0] = (char)('0' + (digits[idx] % 10));
                tmp[1] = (char)('0' + (digits[idx + 1] % 10));
                tmp[2] = '\0';
            } else {
                tmp[0] = (char)('0' + (digits[idx] % 10));
                tmp[1] = '\0';
            }
            append_str(out_buf, max_buf, &pos, tmp);
        }
        if (i + 12 < digit_count || include_header) {
            append_str(out_buf, max_buf, &pos, eol);
        }
    }

    if (out_buf && max_buf > 0) {
        size_t term = (pos < max_buf) ? pos : (max_buf - 1);
        out_buf[term] = '\0';
    }
    return pos;
}

static int ci_contains(const char *hay, size_t hay_len, const char *needle) {
    size_t nlen = strlen(needle);
    size_t i, j;
    if (nlen == 0 || hay_len < nlen) return 0;
    for (i = 0; i + nlen <= hay_len; ++i) {
        int match = 1;
        for (j = 0; j < nlen; ++j) {
            char a = (char)toupper((unsigned char)hay[i + j]);
            char b = (char)toupper((unsigned char)needle[j]);
            if (a != b) { match = 0; break; }
        }
        if (match) return 1;
    }
    return 0;
}

size_t otp_parse_digits(const char *text, size_t text_len,
                        uint8_t *out_digits, size_t max_digits,
                        otp_checkerboard_t *out_detected_cb,
                        otp_role_t *out_detected_role) {
    size_t i = 0, cnt = 0;

    if (out_detected_role) *out_detected_role = OTP_ROLE_UNKNOWN;
    if (!text || text_len == 0) return 0;

    while (i < text_len) {
        size_t line_start = i;
        size_t line_end;
        size_t p;

        while (i < text_len && text[i] != '\r' && text[i] != '\n') {
            i++;
        }
        line_end = i;
        if (i < text_len && text[i] == '\r') i++;
        if (i < text_len && text[i] == '\n') i++;

        /* Trim leading whitespace */
        p = line_start;
        while (p < line_end && (text[p] == ' ' || text[p] == '\t')) p++;
        if (p >= line_end) continue;

        /* Header/comment line starting with ';' (e.g., ";CT-FOX CT") */
        if (text[p] == ';') {
            size_t hlen = line_end - p;
            if (out_detected_cb) {
                if (ci_contains(text + p, hlen, "CT-FOX"))      *out_detected_cb = OTP_CB_CTFOX;
                else if (ci_contains(text + p, hlen, "CT-46"))  *out_detected_cb = OTP_CB_CT46;
                else if (ci_contains(text + p, hlen, "CT-37C")) *out_detected_cb = OTP_CB_CT37C;
                else if (ci_contains(text + p, hlen, "VIC"))    *out_detected_cb = OTP_CB_VIC;
            }
            if (out_detected_role) {
                if (ci_contains(text + p, hlen, " PT"))      *out_detected_role = OTP_ROLE_PT;
                else if (ci_contains(text + p, hlen, " CT")) *out_detected_role = OTP_ROLE_CT;
                else if (ci_contains(text + p, hlen, " KT")) *out_detected_role = OTP_ROLE_KT;
            }
            continue;
        }

        /* Skip optional workbench line offset prefix like "0000:" or "006:" */
        {
            size_t q = p;
            while (q < line_end && text[q] >= '0' && text[q] <= '9') q++;
            if (q > p && q < line_end && text[q] == ':') {
                p = q + 1;
            }
        }

        /* Collect digits on this line */
        for (; p < line_end; ++p) {
            if (text[p] >= '0' && text[p] <= '9') {
                if (out_digits && cnt < max_digits) {
                    out_digits[cnt] = (uint8_t)(text[p] - '0');
                }
                cnt++;
            }
        }
    }

    return cnt;
}

/* =========================================================================
 * Cryptographically Secure Random Digit Generator (Unbiased Rejection)
 * ========================================================================= */

static int os_random_bytes(uint8_t *buf, size_t len) {
#ifdef _WIN32
    HCRYPTPROV hProv = 0;
    BOOL ok;
    if (!CryptAcquireContextA(&hProv, NULL, NULL, PROV_RSA_FULL,
                              CRYPT_VERIFYCONTEXT | CRYPT_SILENT)) {
        return 0;
    }
    ok = CryptGenRandom(hProv, (DWORD)len, buf);
    CryptReleaseContext(hProv, 0);
    return ok ? 1 : 0;
#else
    FILE *fp = fopen("/dev/urandom", "rb");
    size_t got;
    if (!fp) return 0;
    got = fread(buf, 1, len, fp);
    fclose(fp);
    return (got == len) ? 1 : 0;
#endif
}

int otp_generate_random_digits(uint8_t *out_digits, size_t count) {
    uint8_t pool[256];
    size_t filled = 0;

    if (!out_digits || count == 0) return 0;

    while (filled < count) {
        size_t i;
        if (!os_random_bytes(pool, sizeof(pool))) {
            return 0;
        }
        /* Unbiased rejection sampling: 250 = 25 * 10, reject bytes >= 250 */
        for (i = 0; i < sizeof(pool) && filled < count; ++i) {
            if (pool[i] < 250) {
                out_digits[filled++] = (uint8_t)(pool[i] % 10);
            }
        }
    }
    return 1;
}

/* =========================================================================
 * Exact Commodore 64 Starter Demo Vector (from c64_otp.bas / screen_preview)
 * ========================================================================= */

void otp_load_c64_demo(uint8_t *out_plain, size_t *out_plain_len,
                       uint8_t *out_key, size_t *out_key_len,
                       uint8_t *out_cipher, size_t *out_cipher_len) {
    static const char demo_english[] =
        "ATTACK AT DAWN. MEET AT DOCK 04 WITH PAD-7. VERIFY CODE 92/3.";
    /* Exact 61 key groups matching c64_otp.bas lines 9410..9440 & screen_preview.png */
    static const uint8_t demo_key_groups[61] = {
        64,83,66,83,95,18, 16,70,85,31,18,45, 27,91, 4,58,72,39,
        11,84, 6,53,99,21, 47,60,13,88,35,79,  2,44,61,28,90,15,
        73,49,82, 7,56,33, 68,14,92,25,77,40,  9,63,81,19,54,37,
        70,26,88,41, 5,93, 12
    };
    size_t plen, i;

    plen = otp_encode_text(OTP_CB_CTFOX, demo_english, strlen(demo_english),
                           out_plain, OTP_MAX_DIGITS);
    for (i = 0; i < 61; ++i) {
        out_key[i * 2]     = (uint8_t)(demo_key_groups[i] / 10);
        out_key[i * 2 + 1] = (uint8_t)(demo_key_groups[i] % 10);
    }

    if (out_plain_len) *out_plain_len = plen;
    if (out_key_len)   *out_key_len   = 122;

    otp_encrypt_mod10(out_plain, plen, out_key, 122, out_cipher, OTP_MAX_DIGITS);
    if (out_cipher_len) *out_cipher_len = plen;
}
