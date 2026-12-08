#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <commctrl.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../core/otp_core.h"
#include "../../core/keybook.h"
#include "../../core/rtty_dsp.h"
#include "../../core/wav_io.h"
#include "audio_winmm.h"

/* =========================================================================
 * Constants & Control IDs
 * ========================================================================= */

#define APP_CLASS_NAME    "OTPRTTYKeyTrackerWndClass"
#define METER_CLASS_NAME  "OTPRTTYKeyTrackerMeter"
#define PROG_CLASS_NAME   "OTPRTTYKeyTrackerProg"
#define APP_TITLE         "OTP + RTTY + Key Tracker  (C64 Compatible Mod-10, 45.45 Baud & Unique Key IDs)"

#define WM_APP_TX_DONE    (WM_APP + 1)
#define TIMER_UI_POLL     101

enum {
    /* Header / Global */
    ID_TAB_KB = 1001,
    ID_TAB_OTP,
    ID_TAB_RTTY,
    ID_BTN_REF,
    ID_BTN_THEME,
    ID_BTN_FONT,

    /* Tab 1: Key Book Controls */
    ID_CMB_KB_SECTIONS = 1051,
    ID_CMB_KB_GROUPS,
    ID_BTN_KB_GEN,
    ID_BTN_KB_SPLIT,
    ID_BTN_KB_LOAD,
    ID_BTN_KB_SAVE,
    ID_BTN_KB_PARTNER,
    ID_BTN_KB_USE_NEXT,
    ID_BTN_KB_USE_SEL,
    ID_BTN_KB_SEND_RTTY,
    ID_BTN_KB_EXPORT_C64,
    ID_BTN_KB_MARK_USED,
    ID_BTN_KB_BURN,
    ID_BTN_KB_AUTOBURN,
    ID_LST_KEYBOOK,

    /* Tab 2: OTP Workbench Controls */
    ID_CMB_CB = 1101,
    ID_BTN_OTP_NEXT_KEY,
    ID_BTN_OTP_ENC,
    ID_BTN_OTP_DEC,
    ID_BTN_OTP_DEMO,
    ID_BTN_OTP_CLEAR,
    ID_BTN_OTP_SEND_CT,
    ID_BTN_OTP_SEND_KT,
    ID_BTN_OTP_LOAD_KT,
    ID_BTN_OTP_SAVE_KT,
    ID_BTN_OTP_LOAD_CT,
    ID_BTN_OTP_SAVE_CT,
    ID_BTN_OTP_FIND_KEY,
    ID_EDT_OTP_CT,
    ID_EDT_OTP_PT_NUM,
    ID_EDT_OTP_PT_ENG,
    ID_EDT_OTP_KT,

    /* Tab 3: RTTY Modem Controls */
    ID_CMB_OUT = 1201,
    ID_CMB_IN,
    ID_BTN_REFRESH,
    ID_BTN_UOS,
    ID_BTN_REV,
    ID_BTN_TX_LOAD,
    ID_BTN_TX_START,
    ID_BTN_TX_STOP,
    ID_BTN_TX_WAV,
    ID_BTN_TX_CLEAR,
    ID_CTL_TX_PROG,
    ID_EDT_TX,
    ID_BTN_RX_START,
    ID_BTN_RX_STOP,
    ID_BTN_RX_WAV,
    ID_BTN_RX_AUTOLOG,
    ID_BTN_RX_SAVE,
    ID_BTN_RX_CLEAR,
    ID_BTN_RX_TO_CT,
    ID_BTN_RX_TO_KT,
    ID_CTL_RX_METER,
    ID_SLD_SQUELCH,
    ID_EDT_RX
};

enum {
    BSTYLE_NORMAL = 0,
    BSTYLE_PRIMARY,
    BSTYLE_SUCCESS,
    BSTYLE_DANGER,
    BSTYLE_TOGGLE_ON,
    BSTYLE_TAB_ACTIVE,
    BSTYLE_TAB_INACTIVE
};

/* =========================================================================
 * High-Contrast Theme Palette
 * ========================================================================= */

typedef struct {
    COLORREF bg_window, bg_panel, bg_edit;
    COLORREF bg_btn, bg_btn_hover, bg_btn_pressed, bg_btn_disabled;
    COLORREF bg_primary, bg_success, bg_danger, bg_toggle_on, bg_status;
    COLORREF bg_row_alt, bg_row_sel;

    COLORREF fg_text, fg_muted, fg_edit, fg_btn_text, fg_btn_disabled, fg_accent_text;
    COLORREF fg_cipher, fg_plain_num, fg_plain_eng, fg_key;
    COLORREF fg_mark, fg_space, fg_carrier;
    COLORREF border_panel, border_btn, border_focus;
} hc_theme_t;

static const hc_theme_t g_theme_dark = {
    RGB(10,  13,  18),  RGB(20,  26,  36),  RGB(0,   0,   0),
    RGB(30,  39,  54),  RGB(46,  60,  82),  RGB(18,  24,  34),  RGB(22,  26,  32),
    RGB(0,   118, 214), RGB(0,   138, 72),  RGB(198, 34,  34),  RGB(214, 158, 0), RGB(16, 21, 29),
    RGB(14,  18,  25),  RGB(0,   64,  128),

    RGB(255, 255, 255), RGB(186, 202, 222), RGB(255, 255, 255), RGB(255, 255, 255),
    RGB(110, 122, 138), RGB(255, 255, 255),
    RGB(255, 118, 118), RGB(255, 184, 77),  RGB(98,  255, 148), RGB(110, 206, 255),
    RGB(0,   229, 255), RGB(255, 212, 0),   RGB(0,   230, 118),
    RGB(92,  114, 142), RGB(168, 192, 220), RGB(255, 220, 0)
};

static const hc_theme_t g_theme_light = {
    RGB(235, 239, 245), RGB(255, 255, 255), RGB(255, 255, 255),
    RGB(244, 246, 250), RGB(222, 232, 248), RGB(200, 214, 235), RGB(232, 235, 240),
    RGB(0,   68,  158), RGB(0,   104, 55),  RGB(176, 0,   32),  RGB(0,   68,  158), RGB(224, 230, 240),
    RGB(244, 247, 252), RGB(204, 224, 250),

    RGB(0,   0,   0),   RGB(42,  52,  66),  RGB(0,   0,   0),   RGB(0,   0,   0),
    RGB(130, 138, 150), RGB(255, 255, 255),
    RGB(168, 0,   24),  RGB(156, 66,  0),   RGB(0,   98,  46),  RGB(0,   62,  148),
    RGB(0,   82,  176), RGB(178, 72,  0),   RGB(0,   112, 58),
    RGB(32,  42,  56),  RGB(24,  32,  44),  RGB(0,   82,  204)
};

/* =========================================================================
 * Application State
 * ========================================================================= */

typedef struct {
    HWND hwnd;
    HINSTANCE hInst;
    double dpi_scale;

    int active_tab;         /* 0 = Key Book, 1 = OTP Workbench, 2 = RTTY Modem */
    int dark_mode;
    int font_size_idx;
    otp_checkerboard_t cb;
    int auto_burn_on_use;   /* 0 = mark USED_TX/RX, 1 = zero digits immediately */
    int uos_enabled;
    int reverse_tones;
    int squelch_pct;
    int suppress_edit_events;

    /* Key Book & Active Key Tracking */
    keybook_t kb;
    char active_key_id[KB_ID_MAX_LEN];   /* Key currently loaded in KEYTEXT */
    char cipher_key_id[KB_ID_MAX_LEN];   /* Key ID attached to CIPHERTEXT */

    /* OTP Buffers */
    uint8_t pt_digits[OTP_MAX_DIGITS]; size_t pt_len;
    uint8_t kt_digits[OTP_MAX_DIGITS]; size_t kt_len;
    uint8_t ct_digits[OTP_MAX_DIGITS]; size_t ct_len;

    /* Fonts & Brushes */
    HFONT hFontUI, hFontUIBold, hFontTitle, hFontMono;
    HBRUSH hBrWindow, hBrPanel, hBrEdit;
    HWND hHoverBtn;
    WNDPROC origEditProc;

    /* Header */
    HWND hTabKb, hTabOtp, hTabRtty, hBtnRef, hBtnTheme, hBtnFont;

    /* Tab 1: Key Book */
    HWND hLblKbSec, hCmbKbSec, hLblKbGrp, hCmbKbGrp;
    HWND hBtnKbGen, hBtnKbSplit, hBtnKbLoad, hBtnKbSave, hBtnKbPartner;
    HWND hBtnKbUseNext, hBtnKbUseSel, hBtnKbSendRtty, hBtnKbExportC64;
    HWND hBtnKbMarkUsed, hBtnKbBurn, hBtnKbAutoBurn;
    HWND hLstKb;

    /* Tab 2: OTP */
    HWND hLblCb, hCmbCb;
    HWND hBtnOtpNextKey, hBtnOtpEnc, hBtnOtpDec, hBtnOtpDemo, hBtnOtpClear;
    HWND hBtnOtpSendCt, hBtnOtpSendKt, hBtnOtpLoadKt, hBtnOtpSaveKt;
    HWND hBtnOtpLoadCt, hBtnOtpSaveCt, hBtnOtpFindKey;
    HWND hEdtOtpCt, hEdtOtpPtNum, hEdtOtpPtEng, hEdtOtpKt;

    /* Tab 3: RTTY */
    HWND hLblOut, hCmbOut, hLblIn, hCmbIn, hBtnRefresh, hBtnUos, hBtnRev;
    HWND hBtnTxLoad, hBtnTxStart, hBtnTxStop, hBtnTxWav, hBtnTxClear;
    HWND hCtlTxProg, hEdtTx;
    HWND hBtnRxStart, hBtnRxStop, hBtnRxWav, hBtnRxAutoLog, hBtnRxSave, hBtnRxClear;
    HWND hBtnRxToCt, hBtnRxToKt;
    HWND hCtlRxMeter, hLblSquelch, hSldSquelch, hEdtRx;

    /* Audio */
    audio_device_info_t out_devs[AUDIO_MAX_DEVICES]; int out_dev_count;
    audio_device_info_t in_devs[AUDIO_MAX_DEVICES];  int in_dev_count;
    audio_tx_t tx;
    audio_rx_t rx;

    /* Auto-log */
    int autolog_enabled;
    char autolog_path[MAX_PATH];
    FILE *autolog_fp;
    int rx_last_was_cr;
    size_t rx_total_chars;

    /* Cached Layout Rects */
    char status_msg[360];
    RECT rcHeader, rcStatusBar;
    RECT rcKbBar, rcKbListPanel, rcKbSummary;
    RECT rcOtpBar, rcOtpKeyBadge, rcOtpColL, rcOtpColMTop, rcOtpColMBot, rcOtpColR;
    RECT rcTxPanel, rcRxPanel, rcTxStats, rcRxInfo;
} app_t;

static app_t g_app;

static const hc_theme_t *cur_theme(void) { return g_app.dark_mode ? &g_theme_dark : &g_theme_light; }
static int S(int px) { return (int)(px * g_app.dpi_scale + 0.5); }

static void set_status(const char *msg) {
    strncpy(g_app.status_msg, msg, sizeof(g_app.status_msg) - 1);
    g_app.status_msg[sizeof(g_app.status_msg) - 1] = '\0';
    if (g_app.hwnd) InvalidateRect(g_app.hwnd, &g_app.rcStatusBar, FALSE);
}

/* =========================================================================
 * Fonts, Brushes, & File Helpers
 * ========================================================================= */

static int font_exists(const char *face) {
    HDC hdc = GetDC(NULL);
    LOGFONTA lf; HFONT hf, old; char actual[LF_FACESIZE] = {0};
    memset(&lf, 0, sizeof(lf)); strncpy(lf.lfFaceName, face, LF_FACESIZE - 1);
    hf = CreateFontIndirectA(&lf); old = (HFONT)SelectObject(hdc, hf);
    GetTextFaceA(hdc, LF_FACESIZE, actual);
    SelectObject(hdc, old); DeleteObject(hf); ReleaseDC(NULL, hdc);
    return (_stricmp(actual, face) == 0);
}

static void rebuild_fonts_and_brushes(void) {
    static const int mono_pts[3] = { 10, 12, 15 };
    const char *ui_face   = font_exists("Segoe UI") ? "Segoe UI" : "Tahoma";
    const char *mono_face = font_exists("Consolas") ? "Consolas" : "Lucida Console";
    const hc_theme_t *th  = cur_theme();
    int dpi = (int)(96.0 * g_app.dpi_scale + 0.5);

    if (g_app.hFontUI)     DeleteObject(g_app.hFontUI);
    if (g_app.hFontUIBold) DeleteObject(g_app.hFontUIBold);
    if (g_app.hFontTitle)  DeleteObject(g_app.hFontTitle);
    if (g_app.hFontMono)   DeleteObject(g_app.hFontMono);
    if (g_app.hBrWindow)   DeleteObject(g_app.hBrWindow);
    if (g_app.hBrPanel)    DeleteObject(g_app.hBrPanel);
    if (g_app.hBrEdit)     DeleteObject(g_app.hBrEdit);

    g_app.hFontUI = CreateFontA(-MulDiv(9, dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS, ui_face);
    g_app.hFontUIBold = CreateFontA(-MulDiv(9, dpi, 72), 0, 0, 0, FW_BOLD, 0, 0, 0,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS, ui_face);
    g_app.hFontTitle = CreateFontA(-MulDiv(11, dpi, 72), 0, 0, 0, FW_BOLD, 0, 0, 0,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS, ui_face);
    g_app.hFontMono = CreateFontA(-MulDiv(mono_pts[g_app.font_size_idx], dpi, 72),
        0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, mono_face);

    g_app.hBrWindow = CreateSolidBrush(th->bg_window);
    g_app.hBrPanel  = CreateSolidBrush(th->bg_panel);
    g_app.hBrEdit   = CreateSolidBrush(th->bg_edit);

    if (g_app.hwnd) {
        HWND ui_ctls[] = {
            g_app.hTabKb, g_app.hTabOtp, g_app.hTabRtty, g_app.hBtnRef, g_app.hBtnTheme, g_app.hBtnFont,
            g_app.hLblKbSec, g_app.hLblKbGrp, g_app.hBtnKbGen, g_app.hBtnKbSplit,
            g_app.hBtnKbLoad, g_app.hBtnKbSave, g_app.hBtnKbPartner,
            g_app.hBtnKbUseNext, g_app.hBtnKbUseSel, g_app.hBtnKbSendRtty,
            g_app.hBtnKbExportC64, g_app.hBtnKbMarkUsed, g_app.hBtnKbBurn, g_app.hBtnKbAutoBurn,
            g_app.hLblCb, g_app.hBtnOtpNextKey, g_app.hBtnOtpEnc, g_app.hBtnOtpDec,
            g_app.hBtnOtpDemo, g_app.hBtnOtpClear, g_app.hBtnOtpSendCt, g_app.hBtnOtpSendKt,
            g_app.hBtnOtpLoadKt, g_app.hBtnOtpSaveKt, g_app.hBtnOtpLoadCt, g_app.hBtnOtpSaveCt,
            g_app.hBtnOtpFindKey, g_app.hLblOut, g_app.hLblIn, g_app.hBtnRefresh,
            g_app.hBtnUos, g_app.hBtnRev, g_app.hBtnTxLoad, g_app.hBtnTxStart, g_app.hBtnTxStop,
            g_app.hBtnTxWav, g_app.hBtnTxClear, g_app.hBtnRxStart, g_app.hBtnRxStop,
            g_app.hBtnRxWav, g_app.hBtnRxAutoLog, g_app.hBtnRxSave, g_app.hBtnRxClear,
            g_app.hBtnRxToCt, g_app.hBtnRxToKt, g_app.hLblSquelch
        };
        HWND combos[] = { g_app.hCmbKbSec, g_app.hCmbKbGrp, g_app.hCmbCb, g_app.hCmbOut, g_app.hCmbIn };
        HWND monos[]  = { g_app.hEdtOtpCt, g_app.hEdtOtpPtNum, g_app.hEdtOtpPtEng,
                          g_app.hEdtOtpKt, g_app.hEdtTx, g_app.hEdtRx };
        size_t i;
        for (i = 0; i < sizeof(ui_ctls) / sizeof(ui_ctls[0]); ++i)
            if (ui_ctls[i]) SendMessageA(ui_ctls[i], WM_SETFONT, (WPARAM)g_app.hFontUIBold, TRUE);
        for (i = 0; i < sizeof(combos) / sizeof(combos[0]); ++i)
            if (combos[i]) SendMessageA(combos[i], WM_SETFONT, (WPARAM)g_app.hFontUI, TRUE);
        for (i = 0; i < sizeof(monos) / sizeof(monos[0]); ++i)
            if (monos[i]) SendMessageA(monos[i], WM_SETFONT, (WPARAM)g_app.hFontMono, TRUE);
        if (g_app.hLstKb) {
            SendMessageA(g_app.hLstKb, WM_SETFONT, (WPARAM)g_app.hFontMono, TRUE);
            SendMessageA(g_app.hLstKb, LB_SETITEMHEIGHT, 0, S(28));
        }
        RedrawWindow(g_app.hwnd, NULL, NULL,
                     RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }
}

static LRESULT CALLBACK edit_subclass_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_KEYDOWN && wParam == 'A' && (GetKeyState(VK_CONTROL) & 0x8000)) {
        SendMessageA(hwnd, EM_SETSEL, 0, -1);
        return 0;
    }
    return CallWindowProcA(g_app.origEditProc, hwnd, msg, wParam, lParam);
}

static char *get_edit_text(HWND hEdit, size_t *out_len) {
    int len = GetWindowTextLengthA(hEdit);
    char *buf;
    if (len < 0) len = 0;
    buf = (char *)malloc((size_t)len + 1);
    if (!buf) { if (out_len) *out_len = 0; return NULL; }
    GetWindowTextA(hEdit, buf, len + 1);
    if (out_len) *out_len = (size_t)len;
    return buf;
}

static char *read_entire_file(const char *path, size_t *out_len) {
    FILE *fp = fopen(path, "rb");
    long sz; char *buf; size_t rd;
    if (!fp) return NULL;
    fseek(fp, 0, SEEK_END); sz = ftell(fp); fseek(fp, 0, SEEK_SET);
    if (sz < 0 || sz > 4 * 1024 * 1024) { fclose(fp); return NULL; }
    buf = (char *)malloc((size_t)sz + 1);
    if (!buf) { fclose(fp); return NULL; }
    rd = (sz > 0) ? fread(buf, 1, (size_t)sz, fp) : 0;
    buf[rd] = '\0';
    fclose(fp);
    if (out_len) *out_len = rd;
    return buf;
}

/* Forward declarations */
static void switch_tab(int tab_idx);
static void otp_refresh_display(int u_en, int u_pt, int u_kt, int u_ct);
static void update_button_states(void);

/* =========================================================================
 * Key Book UI Sync & Actions
 * ========================================================================= */

static void kb_refresh_listbox(int preserve_sel) {
    int prev = (int)SendMessageA(g_app.hLstKb, LB_GETCURSEL, 0, 0);
    size_t i;

    SendMessageA(g_app.hLstKb, WM_SETREDRAW, FALSE, 0);
    SendMessageA(g_app.hLstKb, LB_RESETCONTENT, 0, 0);
    for (i = 0; i < g_app.kb.count; ++i) {
        SendMessageA(g_app.hLstKb, LB_ADDSTRING, 0, (LPARAM)g_app.kb.entries[i].id);
    }
    if (g_app.kb.count > 0) {
        int sel = (preserve_sel && prev >= 0 && (size_t)prev < g_app.kb.count) ? prev : 0;
        SendMessageA(g_app.hLstKb, LB_SETCURSEL, sel, 0);
    }
    SendMessageA(g_app.hLstKb, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g_app.hLstKb, NULL, TRUE);
    if (g_app.hwnd) {
        InvalidateRect(g_app.hwnd, &g_app.rcKbSummary, FALSE);
        InvalidateRect(g_app.hwnd, &g_app.rcOtpKeyBadge, FALSE);
        InvalidateRect(g_app.hwnd, &g_app.rcStatusBar, FALSE);
    }
}

static int kb_load_index_into_otp(int idx, int switch_to_otp) {
    kb_entry_t *e;
    char msg[220];
    if (idx < 0 || (size_t)idx >= g_app.kb.count) return 0;
    e = &g_app.kb.entries[idx];

    if (e->status == KB_STATUS_BURNED) {
        MessageBoxA(g_app.hwnd,
            "That key section has been BURNED (permanently zeroed) and cannot be used.",
            APP_TITLE, MB_ICONWARNING);
        return 0;
    }

    memcpy(g_app.kt_digits, e->digits, e->digit_count);
    g_app.kt_len = e->digit_count;
    strncpy(g_app.active_key_id, e->id, KB_ID_MAX_LEN - 1);
    g_app.active_key_id[KB_ID_MAX_LEN - 1] = '\0';

    otp_refresh_display(0, 0, 1, 0);
    if (switch_to_otp) switch_tab(1);

    _snprintf(msg, sizeof(msg),
        "Loaded Key ID %s [%s, %u groups] into OTP Keytext.",
        e->id, kb_status_name(e->status), (unsigned)((e->digit_count + 1) / 2));
    msg[sizeof(msg) - 1] = '\0';
    set_status(msg);
    return 1;
}

static void kb_action_use_next_available(int switch_to_otp) {
    size_t min_d = (g_app.pt_len > 0) ? g_app.pt_len : 2;
    int idx = kb_find_next_available(&g_app.kb, min_d);
    if (idx < 0) idx = kb_find_next_available(&g_app.kb, 2);
    if (idx < 0) {
        MessageBoxA(g_app.hwnd,
            "No AVAILABLE unused keys remain in the current Key Book!\n\n"
            "Go to '1. KEY BOOK' and click 'Generate Key Book' to create a fresh set of unique keys.",
            APP_TITLE, MB_ICONWARNING);
        return;
    }
    SendMessageA(g_app.hLstKb, LB_SETCURSEL, idx, 0);
    kb_load_index_into_otp(idx, switch_to_otp);
}

static size_t get_combo_int(HWND hCmb, size_t fallback) {
    char buf[64] = {0};
    int sel = (int)SendMessageA(hCmb, CB_GETCURSEL, 0, 0);
    if (sel < 0) return fallback;
    SendMessageA(hCmb, CB_GETLBTEXT, sel, (LPARAM)buf);
    {
        unsigned long v = strtoul(buf, NULL, 10);
        return (v > 0) ? (size_t)v : fallback;
    }
}

static void kb_action_generate(void) {
    size_t secs = get_combo_int(g_app.hCmbKbSec, 25);
    size_t grps = get_combo_int(g_app.hCmbKbGrp, 128);
    char msg[240];

    if (g_app.kb.count > 0) {
        if (MessageBoxA(g_app.hwnd,
                "Generate a brand-new Key Book? This will replace the currently loaded Key Book in memory.\n"
                "(Remember to Save and Export a Clean Partner Copy for your recipient!)",
                APP_TITLE, MB_YESNO | MB_ICONQUESTION) != IDYES) {
            return;
        }
    }

    {
        HCURSOR oldC = SetCursor(LoadCursorA(NULL, IDC_WAIT));
        int ok = kb_generate_book(&g_app.kb, secs, grps);
        SetCursor(oldC);
        if (!ok) {
            MessageBoxA(g_app.hwnd, "Failed to generate Key Book.", APP_TITLE, MB_ICONERROR);
            return;
        }
    }

    g_app.active_key_id[0] = '\0';
    kb_refresh_listbox(0);
    _snprintf(msg, sizeof(msg),
        "Generated Book %s: %u unique keys (%s .. %s), %u groups each. Save & share a Partner Copy!",
        g_app.kb.book_id, (unsigned)secs,
        g_app.kb.entries[0].id, g_app.kb.entries[secs - 1].id, (unsigned)grps);
    msg[sizeof(msg) - 1] = '\0';
    set_status(msg);
}

static void kb_action_split_raw_file(void) {
    OPENFILENAMEA ofn;
    char path[MAX_PATH] = {0};
    size_t flen = 0, grps, dlen, secs;
    char *raw;
    uint8_t *digits;
    char msg[240];

    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = g_app.hwnd;
    ofn.lpstrFilter = "Raw Key Files (*.txt;*.seq)\0*.txt;*.seq\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile   = path;
    ofn.nMaxFile    = MAX_PATH;
    ofn.Flags       = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    ofn.lpstrTitle  = "Import Large Key File & Split Into Uniquely ID'd Sections";
    if (!GetOpenFileNameA(&ofn)) return;

    raw = read_entire_file(path, &flen);
    if (!raw) { MessageBoxA(g_app.hwnd, "Could not read file.", APP_TITLE, MB_ICONERROR); return; }

    digits = (uint8_t *)malloc(flen + 16);
    if (!digits) { free(raw); return; }
    dlen = otp_parse_digits(raw, flen, digits, flen + 16, NULL, NULL);
    free(raw);

    grps = get_combo_int(g_app.hCmbKbGrp, 128);
    secs = kb_create_from_raw_digits(&g_app.kb, digits, dlen, grps);
    memset(digits, 0, flen + 16);
    free(digits);

    if (secs == 0) {
        MessageBoxA(g_app.hwnd, "No usable numeric key digits found in file.", APP_TITLE, MB_ICONWARNING);
        return;
    }

    g_app.active_key_id[0] = '\0';
    kb_refresh_listbox(0);
    _snprintf(msg, sizeof(msg),
        "Sliced %u raw digits into %u uniquely ID'd key sections (Book %s).",
        (unsigned)dlen, (unsigned)secs, g_app.kb.book_id);
    msg[sizeof(msg) - 1] = '\0';
    set_status(msg);
}

static void kb_action_save(int partner_clean_copy) {
    OPENFILENAMEA ofn;
    char path[MAX_PATH];
    char err[256] = {0};

    if (g_app.kb.count == 0) {
        MessageBoxA(g_app.hwnd, "Key Book is empty.", APP_TITLE, MB_ICONINFORMATION);
        return;
    }

    _snprintf(path, sizeof(path), partner_clean_copy ? "KEYBOOK_%s_PARTNER_COPY.TXT" : "KEYBOOK_%s.TXT",
              g_app.kb.book_id[0] ? g_app.kb.book_id : "OTP");
    path[sizeof(path) - 1] = '\0';

    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = g_app.hwnd;
    ofn.lpstrFilter = "Key Book Files (*.txt)\0*.txt\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile   = path;
    ofn.nMaxFile    = MAX_PATH;
    ofn.lpstrDefExt = "txt";
    ofn.Flags       = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    ofn.lpstrTitle  = partner_clean_copy
                      ? "Export Clean Partner Copy (AVAILABLE Keys Only)"
                      : "Save Key Book (Enables Auto-Save Tracking)";

    if (!GetSaveFileNameA(&ofn)) return;
    if (kb_save_file(&g_app.kb, path, partner_clean_copy, err, sizeof(err))) {
        char msg[320];
        _snprintf(msg, sizeof(msg),
            partner_clean_copy
            ? "Exported clean partner copy (AVAILABLE keys): %s"
            : "Saved Key Book (auto-save tracking active): %s", path);
        msg[sizeof(msg) - 1] = '\0';
        set_status(msg);
        InvalidateRect(g_app.hwnd, &g_app.rcKbSummary, FALSE);
    } else {
        MessageBoxA(g_app.hwnd, err, APP_TITLE, MB_ICONERROR);
    }
}

static void kb_action_load(void) {
    OPENFILENAMEA ofn;
    char path[MAX_PATH] = {0};
    char err[256] = {0};

    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = g_app.hwnd;
    ofn.lpstrFilter = "Key Book Files (*.txt)\0*.txt\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile   = path;
    ofn.nMaxFile    = MAX_PATH;
    ofn.Flags       = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    ofn.lpstrTitle  = "Load Key Book File";
    if (!GetOpenFileNameA(&ofn)) return;

    if (kb_load_file(&g_app.kb, path, err, sizeof(err))) {
        char msg[320];
        kb_refresh_listbox(0);
        _snprintf(msg, sizeof(msg),
            "Loaded Key Book %s (%u sections, auto-save ON): %s",
            g_app.kb.book_id, (unsigned)g_app.kb.count, path);
        msg[sizeof(msg) - 1] = '\0';
        set_status(msg);
    } else {
        MessageBoxA(g_app.hwnd, err, APP_TITLE, MB_ICONERROR);
    }
}

static void kb_action_export_selected_c64(void) {
    int sel = (int)SendMessageA(g_app.hLstKb, LB_GETCURSEL, 0, 0);
    OPENFILENAMEA ofn;
    char path[MAX_PATH];
    char *formatted;
    FILE *fp;
    const kb_entry_t *e;

    if (sel < 0 || (size_t)sel >= g_app.kb.count) return;
    e = &g_app.kb.entries[sel];
    if (e->status == KB_STATUS_BURNED) {
        MessageBoxA(g_app.hwnd, "Cannot export a BURNED key.", APP_TITLE, MB_ICONWARNING);
        return;
    }

    _snprintf(path, sizeof(path), "KEY_%s.TXT", e->id);
    path[sizeof(path) - 1] = '\0';
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = g_app.hwnd;
    ofn.lpstrFilter = "C64 Compatible SEQ / Text (*.txt;*.seq)\0*.txt;*.seq\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile   = path;
    ofn.nMaxFile    = MAX_PATH;
    ofn.lpstrDefExt = "txt";
    ofn.Flags       = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    ofn.lpstrTitle  = "Export Selected Key Section for Commodore 64 / Single File";
    if (!GetSaveFileNameA(&ofn)) return;

    formatted = (char *)malloc(160000);
    if (!formatted) return;
    kb_format_with_key_id(e->digits, e->digit_count, OTP_CB_CTFOX, OTP_ROLE_KT,
                          e->id, 1, 0, "\r\n", formatted, 160000);
    fp = fopen(path, "wb");
    if (fp) {
        char msg[320];
        fwrite(formatted, 1, strlen(formatted), fp);
        fclose(fp);
        _snprintf(msg, sizeof(msg), "Exported Key %s (C64-compatible ;KEY-ID + ;CT-FOX KT): %s", e->id, path);
        msg[sizeof(msg) - 1] = '\0';
        set_status(msg);
    }
    free(formatted);
}

static void kb_action_send_selected_rtty(void) {
    int sel = (int)SendMessageA(g_app.hLstKb, LB_GETCURSEL, 0, 0);
    const kb_entry_t *e;
    char *formatted;
    char msg[220];

    if (sel < 0 || (size_t)sel >= g_app.kb.count) return;
    e = &g_app.kb.entries[sel];
    if (e->status == KB_STATUS_BURNED) {
        MessageBoxA(g_app.hwnd, "Cannot transmit a BURNED key.", APP_TITLE, MB_ICONWARNING);
        return;
    }

    formatted = (char *)malloc(160000);
    if (!formatted) return;
    kb_format_with_key_id(e->digits, e->digit_count, g_app.cb, OTP_ROLE_KT,
                          e->id, 1, 0, "\r\n", formatted, 160000);
    SetWindowTextA(g_app.hEdtTx, formatted);
    free(formatted);

    switch_tab(2);
    _snprintf(msg, sizeof(msg),
        "Loaded Key %s into RTTY TX (with ;KEY-ID header for partner key exchange).", e->id);
    msg[sizeof(msg) - 1] = '\0';
    set_status(msg);
}

/* =========================================================================
 * OTP Workbench Sync, Anti-Reuse Encryption & Auto-ID Decryption
 * ========================================================================= */

static void otp_refresh_display(int u_en, int u_pt, int u_kt, int u_ct) {
    char *buf = (char *)malloc(160000);
    if (!buf) return;

    g_app.suppress_edit_events = 1;
    if (u_pt) {
        otp_format_groups(g_app.pt_digits, g_app.pt_len, g_app.cb, OTP_ROLE_PT, 0, 1, "\r\n", buf, 160000);
        SetWindowTextA(g_app.hEdtOtpPtNum, buf);
    }
    if (u_kt) {
        if (g_app.active_key_id[0]) {
            char hdr[96];
            _snprintf(hdr, sizeof(hdr), ";KEY-ID: %s\r\n", g_app.active_key_id);
            hdr[sizeof(hdr) - 1] = '\0';
            strcpy(buf, hdr);
            otp_format_groups(g_app.kt_digits, g_app.kt_len, g_app.cb, OTP_ROLE_KT,
                              0, 1, "\r\n", buf + strlen(hdr), 160000 - strlen(hdr));
        } else {
            otp_format_groups(g_app.kt_digits, g_app.kt_len, g_app.cb, OTP_ROLE_KT, 0, 1, "\r\n", buf, 160000);
        }
        SetWindowTextA(g_app.hEdtOtpKt, buf);
    }
    if (u_ct) {
        if (g_app.cipher_key_id[0] && g_app.ct_len > 0) {
            char hdr[96];
            _snprintf(hdr, sizeof(hdr), ";KEY-ID: %s\r\n", g_app.cipher_key_id);
            hdr[sizeof(hdr) - 1] = '\0';
            strcpy(buf, hdr);
            otp_format_groups(g_app.ct_digits, g_app.ct_len, g_app.cb, OTP_ROLE_CT,
                              0, 1, "\r\n", buf + strlen(hdr), 160000 - strlen(hdr));
        } else {
            otp_format_groups(g_app.ct_digits, g_app.ct_len, g_app.cb, OTP_ROLE_CT, 0, 1, "\r\n", buf, 160000);
        }
        SetWindowTextA(g_app.hEdtOtpCt, buf);
    }
    if (u_en) {
        otp_decode_digits(g_app.cb, g_app.pt_digits, g_app.pt_len, buf, 160000);
        SetWindowTextA(g_app.hEdtOtpPtEng, buf);
    }
    g_app.suppress_edit_events = 0;
    free(buf);

    if (g_app.hwnd) {
        InvalidateRect(g_app.hwnd, &g_app.rcOtpKeyBadge, FALSE);
        InvalidateRect(g_app.hwnd, &g_app.rcOtpColL, FALSE);
        InvalidateRect(g_app.hwnd, &g_app.rcOtpColMTop, FALSE);
        InvalidateRect(g_app.hwnd, &g_app.rcOtpColR, FALSE);
        InvalidateRect(g_app.hwnd, &g_app.rcStatusBar, FALSE);
    }
}

static void otp_sync_from_english(void) {
    size_t len = 0;
    char *eng = get_edit_text(g_app.hEdtOtpPtEng, &len);
    if (!eng) return;
    g_app.pt_len = otp_encode_text(g_app.cb, eng, len, g_app.pt_digits, OTP_MAX_DIGITS);
    free(eng);
    otp_refresh_display(0, 1, 0, 0);
}

static void otp_sync_from_key_box(void) {
    size_t len = 0;
    char *txt = get_edit_text(g_app.hEdtOtpKt, &len);
    char det_id[KB_ID_MAX_LEN] = {0};
    if (!txt) return;
    g_app.kt_len = otp_parse_digits(txt, len, g_app.kt_digits, OTP_MAX_DIGITS, NULL, NULL);
    if (kb_extract_key_id(txt, len, det_id, sizeof(det_id))) {
        strncpy(g_app.active_key_id, det_id, KB_ID_MAX_LEN - 1);
        g_app.active_key_id[KB_ID_MAX_LEN - 1] = '\0';
    } else {
        g_app.active_key_id[0] = '\0';
    }
    free(txt);
    if (g_app.hwnd) {
        InvalidateRect(g_app.hwnd, &g_app.rcOtpKeyBadge, FALSE);
        InvalidateRect(g_app.hwnd, &g_app.rcStatusBar, FALSE);
    }
}

static void otp_sync_from_cipher_box(void) {
    size_t len = 0;
    char *txt = get_edit_text(g_app.hEdtOtpCt, &len);
    char det_id[KB_ID_MAX_LEN] = {0};
    if (!txt) return;
    g_app.ct_len = otp_parse_digits(txt, len, g_app.ct_digits, OTP_MAX_DIGITS, NULL, NULL);
    if (kb_extract_key_id(txt, len, det_id, sizeof(det_id))) {
        strncpy(g_app.cipher_key_id, det_id, KB_ID_MAX_LEN - 1);
        g_app.cipher_key_id[KB_ID_MAX_LEN - 1] = '\0';
    } else {
        g_app.cipher_key_id[0] = '\0';
    }
    free(txt);
    if (g_app.hwnd) {
        InvalidateRect(g_app.hwnd, &g_app.rcOtpColL, FALSE);
        InvalidateRect(g_app.hwnd, &g_app.rcStatusBar, FALSE);
    }
}

static int otp_try_automatch_cipher_key(int notify_if_missing) {
    int idx;
    char msg[260];
    if (!g_app.cipher_key_id[0]) {
        if (notify_if_missing) {
            MessageBoxA(g_app.hwnd, "No ;KEY-ID: tag found in the Ciphertext.", APP_TITLE, MB_ICONINFORMATION);
        }
        return 0;
    }
    idx = kb_find_by_id(&g_app.kb, g_app.cipher_key_id);
    if (idx < 0) {
        if (notify_if_missing) {
            _snprintf(msg, sizeof(msg),
                "Ciphertext requires Key ID: %s\n\n"
                "That Key ID is not in your currently loaded Key Book.\n"
                "Load the matching Key Book in '1. KEY BOOK' or load the key file manually.",
                g_app.cipher_key_id);
            msg[sizeof(msg) - 1] = '\0';
            MessageBoxA(g_app.hwnd, msg, APP_TITLE, MB_ICONWARNING);
        }
        return 0;
    }
    if (g_app.kb.entries[idx].status == KB_STATUS_BURNED) {
        if (notify_if_missing) {
            _snprintf(msg, sizeof(msg),
                "Key ID %s was found in your Key Book, but it is BURNED (zeroed)!",
                g_app.cipher_key_id);
            msg[sizeof(msg) - 1] = '\0';
            MessageBoxA(g_app.hwnd, msg, APP_TITLE, MB_ICONWARNING);
        }
        return 0;
    }
    kb_load_index_into_otp(idx, 0);
    return 1;
}

static void otp_action_encrypt(void) {
    int kb_idx = -1;
    char msg[320];

    otp_sync_from_english();
    otp_sync_from_key_box();

    if (g_app.pt_len == 0) {
        MessageBoxA(g_app.hwnd, "Type plain English in the green PLAIN ENGLISH box first.",
                    APP_TITLE, MB_ICONINFORMATION);
        return;
    }

    /* ANTI-REUSE CHECK against Key Book! */
    if (g_app.active_key_id[0]) {
        kb_idx = kb_find_by_id(&g_app.kb, g_app.active_key_id);
        if (kb_idx >= 0 && !kb_can_encrypt(g_app.kb.entries[kb_idx].status)) {
            _snprintf(msg, sizeof(msg),
                "KEY REUSE BLOCKED!\n\n"
                "Key ID %s is already marked [%s]!\n"
                "Reusing a One-Time Pad key destroys secrecy (two-time pad attack).\n\n"
                "Would you like to automatically load the next AVAILABLE unused key instead?",
                g_app.active_key_id, kb_status_name(g_app.kb.entries[kb_idx].status));
            msg[sizeof(msg) - 1] = '\0';
            if (MessageBoxA(g_app.hwnd, msg, "OTP Anti-Reuse Protection",
                            MB_YESNO | MB_ICONSTOP) == IDYES) {
                kb_action_use_next_available(0);
            }
            return;
        }
    }

    if (g_app.kt_len < g_app.pt_len) {
        _snprintf(msg, sizeof(msg),
            "Keytext (%u digits) is shorter than Plaintext (%u digits).\n"
            "Click 'Next Unused Key' or generate a Key Book with larger sections.",
            (unsigned)g_app.kt_len, (unsigned)g_app.pt_len);
        msg[sizeof(msg) - 1] = '\0';
        MessageBoxA(g_app.hwnd, msg, APP_TITLE, MB_ICONWARNING);
        return;
    }

    if (otp_encrypt_mod10(g_app.pt_digits, g_app.pt_len,
                          g_app.kt_digits, g_app.kt_len,
                          g_app.ct_digits, OTP_MAX_DIGITS)) {
        g_app.ct_len = g_app.pt_len;
        strncpy(g_app.cipher_key_id, g_app.active_key_id, KB_ID_MAX_LEN - 1);
        g_app.cipher_key_id[KB_ID_MAX_LEN - 1] = '\0';

        /* Mark key as USED_TX (or BURNED if Auto-Burn is ON) & auto-save! */
        if (kb_idx >= 0) {
            kb_mark_used_tx(&g_app.kb, kb_idx, g_app.auto_burn_on_use);
            if (g_app.auto_burn_on_use) {
                memset(g_app.kt_digits, 0, sizeof(g_app.kt_digits));
                g_app.kt_len = 0;
            }
            kb_refresh_listbox(1);
        }

        otp_refresh_display(0, 1, 1, 1);
        if (g_app.cipher_key_id[0]) {
            _snprintf(msg, sizeof(msg),
                "Encrypted %u groups with Key %s (now marked %s to prevent reuse!). Ready to Send Cipher -> RTTY.",
                (unsigned)((g_app.ct_len + 1) / 2), g_app.cipher_key_id,
                g_app.auto_burn_on_use ? "BURNED" : "USED_TX");
        } else {
            _snprintf(msg, sizeof(msg),
                "Encrypted %u groups with custom untracked key. (Tip: Use Key Book for automatic Key IDs & reuse lock.)",
                (unsigned)((g_app.ct_len + 1) / 2));
        }
        msg[sizeof(msg) - 1] = '\0';
        set_status(msg);
    }
}

static void otp_action_decrypt(void) {
    int kb_idx = -1;
    char msg[260];

    otp_sync_from_cipher_box();
    otp_sync_from_key_box();

    if (g_app.ct_len == 0) {
        MessageBoxA(g_app.hwnd, "Load, paste, or import Ciphertext first.", APP_TITLE, MB_ICONINFORMATION);
        return;
    }

    /* If ciphertext specifies a Key ID that doesn't match currently loaded key, auto-lookup! */
    if (g_app.cipher_key_id[0] &&
        _stricmp(g_app.cipher_key_id, g_app.active_key_id) != 0) {
        otp_try_automatch_cipher_key(0);
    }

    if (g_app.kt_len < g_app.ct_len) {
        _snprintf(msg, sizeof(msg),
            "Keytext (%u digits) is too short for Ciphertext (%u digits).\n%s%s",
            (unsigned)g_app.kt_len, (unsigned)g_app.ct_len,
            g_app.cipher_key_id[0] ? "Required Key ID: " : "",
            g_app.cipher_key_id[0] ? g_app.cipher_key_id : "Load the matching key first.");
        msg[sizeof(msg) - 1] = '\0';
        MessageBoxA(g_app.hwnd, msg, APP_TITLE, MB_ICONWARNING);
        return;
    }

    if (otp_decrypt_mod10(g_app.ct_digits, g_app.ct_len,
                          g_app.kt_digits, g_app.kt_len,
                          g_app.pt_digits, OTP_MAX_DIGITS)) {
        g_app.pt_len = g_app.ct_len;
        if (g_app.active_key_id[0]) {
            kb_idx = kb_find_by_id(&g_app.kb, g_app.active_key_id);
            if (kb_idx >= 0 && g_app.kb.entries[kb_idx].status == KB_STATUS_AVAILABLE) {
                kb_mark_used_rx(&g_app.kb, kb_idx, g_app.auto_burn_on_use);
                kb_refresh_listbox(1);
            }
        }
        otp_refresh_display(1, 1, 1, 1);
        _snprintf(msg, sizeof(msg),
            "Decrypted %u groups%s%s [%s].",
            (unsigned)((g_app.pt_len + 1) / 2),
            g_app.active_key_id[0] ? " using Key " : "",
            g_app.active_key_id[0] ? g_app.active_key_id : "",
            otp_cb_tag(g_app.cb));
        msg[sizeof(msg) - 1] = '\0';
        set_status(msg);
    }
}

static void otp_action_load_demo(void) {
    g_app.cb = OTP_CB_CTFOX;
    SendMessageA(g_app.hCmbCb, CB_SETCURSEL, 0, 0);
    otp_load_c64_demo(g_app.pt_digits, &g_app.pt_len,
                      g_app.kt_digits, &g_app.kt_len,
                      g_app.ct_digits, &g_app.ct_len);
    strcpy(g_app.active_key_id, "C64-DEMO");
    strcpy(g_app.cipher_key_id, "C64-DEMO");
    otp_refresh_display(1, 1, 1, 1);
    set_status("Loaded exact Commodore 64 CT-FOX demo (61 groups, 100% C64 compatible).");
}

static void otp_action_clear_all(void) {
    memset(g_app.pt_digits, 0, sizeof(g_app.pt_digits));
    memset(g_app.kt_digits, 0, sizeof(g_app.kt_digits));
    memset(g_app.ct_digits, 0, sizeof(g_app.ct_digits));
    g_app.pt_len = g_app.kt_len = g_app.ct_len = 0;
    g_app.active_key_id[0] = '\0';
    g_app.cipher_key_id[0] = '\0';
    otp_refresh_display(1, 1, 1, 1);
    set_status("Cleared OTP workbench buffers.");
}

static void otp_save_role_file(otp_role_t role) {
    OPENFILENAMEA ofn;
    char path[MAX_PATH];
    const uint8_t *digits; size_t dlen; const char *kid;
    char *formatted; FILE *fp;

    if (role == OTP_ROLE_KT) {
        otp_sync_from_key_box();
        digits = g_app.kt_digits; dlen = g_app.kt_len; kid = g_app.active_key_id;
        _snprintf(path, sizeof(path), "OTP_KEY_%s.TXT", kid[0] ? kid : "CUSTOM");
    } else {
        otp_sync_from_cipher_box();
        digits = g_app.ct_digits; dlen = g_app.ct_len; kid = g_app.cipher_key_id;
        _snprintf(path, sizeof(path), "OTP_CIPHER_%s.TXT", kid[0] ? kid : "MSG");
    }
    path[sizeof(path) - 1] = '\0';
    if (dlen == 0) { MessageBoxA(g_app.hwnd, "Buffer is empty.", APP_TITLE, MB_ICONINFORMATION); return; }

    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = g_app.hwnd;
    ofn.lpstrFilter = "OTP / C64 SEQ (*.txt;*.seq)\0*.txt;*.seq\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = path; ofn.nMaxFile = MAX_PATH; ofn.lpstrDefExt = "txt";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    ofn.lpstrTitle = "Save C64-Compatible File (with Visible ;KEY-ID)";
    if (!GetSaveFileNameA(&ofn)) return;

    formatted = (char *)malloc(160000);
    if (!formatted) return;
    kb_format_with_key_id(digits, dlen, g_app.cb, role, kid, 1, 0, "\r\n", formatted, 160000);
    fp = fopen(path, "wb");
    if (fp) {
        fwrite(formatted, 1, strlen(formatted), fp);
        fclose(fp);
        set_status("Saved C64-compatible OTP file with visible ;KEY-ID header.");
    }
    free(formatted);
}

static void otp_load_role_file(otp_role_t role) {
    OPENFILENAMEA ofn;
    char path[MAX_PATH] = {0};
    size_t flen = 0, got;
    char *raw;
    otp_checkerboard_t dcb = g_app.cb;
    otp_role_t drole = OTP_ROLE_UNKNOWN;
    char det_id[KB_ID_MAX_LEN] = {0};

    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = g_app.hwnd;
    ofn.lpstrFilter = "OTP / C64 SEQ (*.txt;*.seq)\0*.txt;*.seq\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = path; ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    ofn.lpstrTitle = (role == OTP_ROLE_KT) ? "Load Key File" : "Load Ciphertext File";
    if (!GetOpenFileNameA(&ofn)) return;

    raw = read_entire_file(path, &flen);
    if (!raw) return;

    kb_extract_key_id(raw, flen, det_id, sizeof(det_id));
    if (role == OTP_ROLE_KT) {
        got = otp_parse_digits(raw, flen, g_app.kt_digits, OTP_MAX_DIGITS, &dcb, &drole);
        g_app.kt_len = got;
        strncpy(g_app.active_key_id, det_id, KB_ID_MAX_LEN - 1);
        g_app.active_key_id[KB_ID_MAX_LEN - 1] = '\0';
        otp_refresh_display(0, 0, 1, 0);
        set_status("Loaded Key file into OTP Keytext.");
    } else {
        got = otp_parse_digits(raw, flen, g_app.ct_digits, OTP_MAX_DIGITS, &dcb, &drole);
        g_app.ct_len = got;
        g_app.cb = dcb;
        SendMessageA(g_app.hCmbCb, CB_SETCURSEL, (WPARAM)g_app.cb, 0);
        strncpy(g_app.cipher_key_id, det_id, KB_ID_MAX_LEN - 1);
        g_app.cipher_key_id[KB_ID_MAX_LEN - 1] = '\0';
        otp_refresh_display(0, 0, 0, 1);
        if (det_id[0] && otp_try_automatch_cipher_key(0)) {
            char msg[240];
            _snprintf(msg, sizeof(msg),
                "Loaded Ciphertext & auto-matched Key ID %s from Key Book! Click DECRYPT (C - K).", det_id);
            msg[sizeof(msg) - 1] = '\0';
            set_status(msg);
        } else {
            set_status("Loaded Ciphertext file.");
        }
    }
    free(raw);
}

static void otp_send_to_rtty(otp_role_t role) {
    const uint8_t *d; size_t len; const char *kid;
    char *formatted; char msg[240];

    if (role == OTP_ROLE_KT) {
        otp_sync_from_key_box();
        d = g_app.kt_digits; len = g_app.kt_len; kid = g_app.active_key_id;
    } else {
        otp_sync_from_cipher_box();
        d = g_app.ct_digits; len = g_app.ct_len; kid = g_app.cipher_key_id;
    }
    if (len == 0) {
        MessageBoxA(g_app.hwnd, "Buffer is empty.", APP_TITLE, MB_ICONINFORMATION);
        return;
    }
    formatted = (char *)malloc(160000);
    if (!formatted) return;
    kb_format_with_key_id(d, len, g_app.cb, role, kid, 1, 0, "\r\n", formatted, 160000);
    SetWindowTextA(g_app.hEdtTx, formatted);
    free(formatted);

    switch_tab(2);
    _snprintf(msg, sizeof(msg),
        "Loaded %s%s%s into RTTY TX. Click 'Transmit Audio' or 'Save .WAV File...'.",
        (role == OTP_ROLE_KT) ? "KEYTEXT" : "CIPHERTEXT",
        kid[0] ? " (Key ID: " : "", kid[0] ? kid : "");
    if (kid[0]) strncat(msg, ")", sizeof(msg) - strlen(msg) - 1);
    set_status(msg);
}

static void rtty_import_rx_to_otp(otp_role_t role) {
    size_t len = 0, got;
    char *rx_txt = get_edit_text(g_app.hEdtRx, &len);
    otp_checkerboard_t dcb = g_app.cb;
    otp_role_t drole = OTP_ROLE_UNKNOWN;
    char det_id[KB_ID_MAX_LEN] = {0};
    char msg[280];

    if (!rx_txt || len == 0) {
        free(rx_txt);
        MessageBoxA(g_app.hwnd, "Receive buffer is empty.", APP_TITLE, MB_ICONINFORMATION);
        return;
    }

    kb_extract_key_id(rx_txt, len, det_id, sizeof(det_id));

    if (role == OTP_ROLE_KT) {
        got = otp_parse_digits(rx_txt, len, g_app.kt_digits, OTP_MAX_DIGITS, &dcb, &drole);
        g_app.kt_len = got;
        if (got > 0) {
            int added = kb_add_entry(&g_app.kb, det_id[0] ? det_id : NULL,
                                     g_app.kt_digits, got, KB_STATUS_AVAILABLE, "-");
            if (added >= 0) {
                strncpy(g_app.active_key_id, g_app.kb.entries[added].id, KB_ID_MAX_LEN - 1);
                g_app.active_key_id[KB_ID_MAX_LEN - 1] = '\0';
                kb_autosave(&g_app.kb);
                kb_refresh_listbox(0);
            }
        }
        otp_refresh_display(0, 0, 1, 0);
        switch_tab(1);
        _snprintf(msg, sizeof(msg),
            "Imported received Key %s (%u groups) into Key Book & OTP Keytext!",
            g_app.active_key_id[0] ? g_app.active_key_id : "(untracked)",
            (unsigned)((got + 1) / 2));
        msg[sizeof(msg) - 1] = '\0';
        set_status(msg);
    } else {
        got = otp_parse_digits(rx_txt, len, g_app.ct_digits, OTP_MAX_DIGITS, &dcb, &drole);
        g_app.ct_len = got;
        g_app.cb = dcb;
        SendMessageA(g_app.hCmbCb, CB_SETCURSEL, (WPARAM)g_app.cb, 0);
        strncpy(g_app.cipher_key_id, det_id, KB_ID_MAX_LEN - 1);
        g_app.cipher_key_id[KB_ID_MAX_LEN - 1] = '\0';
        otp_refresh_display(0, 0, 0, 1);
        switch_tab(1);
        if (det_id[0] && otp_try_automatch_cipher_key(0)) {
            _snprintf(msg, sizeof(msg),
                "Imported Ciphertext & AUTO-MATCHED Key ID %s from Key Book! Click 'DECRYPT (C - K)'.",
                det_id);
        } else if (det_id[0]) {
            _snprintf(msg, sizeof(msg),
                "Imported Ciphertext (requires Key ID %s - not found in current Key Book).", det_id);
        } else {
            _snprintf(msg, sizeof(msg),
                "Imported %u groups into Ciphertext (no ;KEY-ID header present).",
                (unsigned)((got + 1) / 2));
        }
        msg[sizeof(msg) - 1] = '\0';
        set_status(msg);
    }
    free(rx_txt);
}

/* =========================================================================
 * RTTY File & Audio Helpers
 * ========================================================================= */

static void append_rx_chars(const char *chars, size_t count) {
    char formatted[4096]; size_t fi = 0, i;
    if (!chars || count == 0) return;
    for (i = 0; i < count && fi + 2 < sizeof(formatted); ++i) {
        char c = chars[i];
        if (c == '\r') { formatted[fi++] = '\r'; formatted[fi++] = '\n'; g_app.rx_last_was_cr = 1; g_app.rx_total_chars++; }
        else if (c == '\n') { if (!g_app.rx_last_was_cr) { formatted[fi++] = '\r'; formatted[fi++] = '\n'; g_app.rx_total_chars++; } g_app.rx_last_was_cr = 0; }
        else { formatted[fi++] = c; g_app.rx_last_was_cr = 0; g_app.rx_total_chars++; }
    }
    formatted[fi] = '\0';
    if (fi > 0) {
        int cur = GetWindowTextLengthA(g_app.hEdtRx);
        SendMessageA(g_app.hEdtRx, EM_SETSEL, (WPARAM)cur, (LPARAM)cur);
        SendMessageA(g_app.hEdtRx, EM_REPLACESEL, FALSE, (LPARAM)formatted);
        SendMessageA(g_app.hEdtRx, EM_SCROLLCARET, 0, 0);
        if (g_app.autolog_enabled && g_app.autolog_fp) {
            fwrite(formatted, 1, fi, g_app.autolog_fp);
            fflush(g_app.autolog_fp);
        }
    }
}

typedef struct { char *buf; size_t len, cap; } wav_acc_t;
static void wav_dec_cb(char ch, void *ud) {
    wav_acc_t *a = (wav_acc_t *)ud;
    if (a->len + 1 >= a->cap) {
        size_t nc = a->cap ? a->cap * 2 : 4096;
        char *nb = (char *)realloc(a->buf, nc);
        if (!nb) return;
        a->buf = nb; a->cap = nc;
    }
    a->buf[a->len++] = ch;
}

static void rtty_decode_wav_path(const char *path) {
    int16_t *pcm = NULL; size_t samples = 0; int sr = 0; char err[256] = {0};
    rtty_demod_t demod; wav_acc_t acc; HCURSOR oldC;
    memset(&acc, 0, sizeof(acc));
    oldC = SetCursor(LoadCursorA(NULL, IDC_WAIT));
    if (!wav_load_pcm16_mono(path, &pcm, &samples, &sr, err, sizeof(err))) {
        SetCursor(oldC); MessageBoxA(g_app.hwnd, err, APP_TITLE, MB_ICONERROR); return;
    }
    rtty_demod_init(&demod, sr, g_app.reverse_tones, g_app.uos_enabled,
                    (double)g_app.squelch_pct / 100.0, wav_dec_cb, &acc);
    rtty_demod_process(&demod, pcm, samples);
    free(pcm); SetCursor(oldC);
    if (acc.len > 0) {
        append_rx_chars(acc.buf, acc.len);
        set_status("Decoded RTTY WAV! Click 'Import RX -> Cipher' (auto-matches Key ID) or 'Import RX -> Key'.");
    } else {
        set_status("No RTTY signal decoded from WAV.");
    }
    free(acc.buf);
    InvalidateRect(g_app.hwnd, &g_app.rcRxInfo, FALSE);
}

static void refresh_audio_devices(void) {
    int i;
    SendMessageA(g_app.hCmbOut, CB_RESETCONTENT, 0, 0);
    g_app.out_dev_count = audio_list_output_devices(g_app.out_devs, AUDIO_MAX_DEVICES);
    for (i = 0; i < g_app.out_dev_count; ++i)
        SendMessageA(g_app.hCmbOut, CB_ADDSTRING, 0, (LPARAM)g_app.out_devs[i].name);
    SendMessageA(g_app.hCmbOut, CB_SETCURSEL, 0, 0);

    SendMessageA(g_app.hCmbIn, CB_RESETCONTENT, 0, 0);
    g_app.in_dev_count = audio_list_input_devices(g_app.in_devs, AUDIO_MAX_DEVICES);
    for (i = 0; i < g_app.in_dev_count; ++i)
        SendMessageA(g_app.hCmbIn, CB_ADDSTRING, 0, (LPARAM)g_app.in_devs[i].name);
    SendMessageA(g_app.hCmbIn, CB_SETCURSEL, 0, 0);
}

static UINT sel_out_dev(void) {
    int i = (int)SendMessageA(g_app.hCmbOut, CB_GETCURSEL, 0, 0);
    return (i >= 0 && i < g_app.out_dev_count) ? g_app.out_devs[i].id : WAVE_MAPPER;
}
static UINT sel_in_dev(void) {
    int i = (int)SendMessageA(g_app.hCmbIn, CB_GETCURSEL, 0, 0);
    return (i >= 0 && i < g_app.in_dev_count) ? g_app.in_devs[i].id : WAVE_MAPPER;
}

static void update_button_states(void) {
    int tx_on = audio_tx_is_running(&g_app.tx);
    int rx_on = audio_rx_is_running(&g_app.rx);
    EnableWindow(g_app.hBtnTxStart, !tx_on); EnableWindow(g_app.hBtnTxStop, tx_on);
    EnableWindow(g_app.hBtnTxLoad,  !tx_on); EnableWindow(g_app.hBtnTxWav,  !tx_on);
    EnableWindow(g_app.hBtnRxStart, !rx_on); EnableWindow(g_app.hBtnRxStop, rx_on);
    EnableWindow(g_app.hBtnRxWav,   !rx_on);

    SetWindowTextA(g_app.hBtnTheme, g_app.dark_mode ? "Theme: Dark HC" : "Theme: Light HC");
    SetWindowTextA(g_app.hBtnFont,  g_app.font_size_idx == 0 ? "Font: M" : (g_app.font_size_idx == 1 ? "Font: L" : "Font: XL"));
    SetWindowTextA(g_app.hBtnKbAutoBurn, g_app.auto_burn_on_use ? "Auto-Burn: ON" : "Auto-Burn: OFF");
    SetWindowTextA(g_app.hBtnUos, g_app.uos_enabled ? "UOS: ON" : "UOS: OFF");
    SetWindowTextA(g_app.hBtnRev, g_app.reverse_tones ? "REV: ON" : "REV: OFF");
    SetWindowTextA(g_app.hBtnRxAutoLog, g_app.autolog_enabled ? "Auto-Log .TXT: ON" : "Auto-Log .TXT: OFF");

    InvalidateRect(g_app.hTabKb, NULL, FALSE);
    InvalidateRect(g_app.hTabOtp, NULL, FALSE);
    InvalidateRect(g_app.hTabRtty, NULL, FALSE);
}

/* =========================================================================
 * Custom Owner-Drawn Controls: Key Book Ledger Row, Buttons, Meter, Prog
 * ========================================================================= */

static void draw_keybook_row(const DRAWITEMSTRUCT *dis) {
    const hc_theme_t *th = cur_theme();
    int idx = (int)dis->itemID;
    RECT rc = dis->rcItem;
    int sel = (dis->itemState & ODS_SELECTED) != 0;
    HBRUSH hb;
    const kb_entry_t *e;
    COLORREF st_bg, st_fg;
    char preview[48] = {0}, line[128];

    if (idx < 0 || (size_t)idx >= g_app.kb.count) return;
    e = &g_app.kb.entries[idx];

    hb = CreateSolidBrush(sel ? th->bg_row_sel : ((idx & 1) ? th->bg_row_alt : th->bg_edit));
    FillRect(dis->hDC, &rc, hb);
    DeleteObject(hb);

    /* Status Pill */
    switch (e->status) {
        case KB_STATUS_AVAILABLE: st_bg = th->bg_success;      st_fg = th->fg_accent_text; break;
        case KB_STATUS_USED_TX:   st_bg = th->bg_danger;       st_fg = th->fg_accent_text; break;
        case KB_STATUS_USED_RX:   st_bg = th->bg_toggle_on;    st_fg = g_app.dark_mode ? RGB(0,0,0) : th->fg_accent_text; break;
        default:                  st_bg = th->bg_btn_disabled; st_fg = th->fg_btn_disabled; break;
    }

    SetBkMode(dis->hDC, TRANSPARENT);
    SelectObject(dis->hDC, g_app.hFontMono);

    /* Col 1: Key ID */
    {
        RECT rId = { rc.left + S(10), rc.top, rc.left + S(160), rc.bottom };
        SetTextColor(dis->hDC, (e->status == KB_STATUS_BURNED) ? th->fg_btn_disabled : th->fg_key);
        DrawTextA(dis->hDC, e->id, -1, &rId, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    /* Col 2: Status Badge Pill */
    {
        RECT rSt = { rc.left + S(168), rc.top + S(3), rc.left + S(320), rc.bottom - S(3) };
        const char *st_lbl = (e->status == KB_STATUS_AVAILABLE) ? "AVAILABLE" :
                             (e->status == KB_STATUS_USED_TX)   ? "USED_TX (LOCK)" :
                             (e->status == KB_STATUS_USED_RX)   ? "USED_RX (NO TX)" : "BURNED (ZERO)";
        hb = CreateSolidBrush(st_bg); FillRect(dis->hDC, &rSt, hb); DeleteObject(hb);
        SetTextColor(dis->hDC, st_fg);
        SelectObject(dis->hDC, g_app.hFontUIBold);
        DrawTextA(dis->hDC, st_lbl, -1, &rSt, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    /* Col 3: Size + Timestamp + Preview */
    SelectObject(dis->hDC, g_app.hFontMono);
    if (e->status == KB_STATUS_BURNED) {
        strcpy(preview, "[PERMANENTLY ZEROED]");
    } else if (e->digit_count >= 8) {
        _snprintf(preview, sizeof(preview), "%d%d %d%d %d%d %d%d ...",
                  e->digits[0], e->digits[1], e->digits[2], e->digits[3],
                  e->digits[4], e->digits[5], e->digits[6], e->digits[7]);
    } else {
        strcpy(preview, "...");
    }
    _snprintf(line, sizeof(line), "%4u grp  |  Used: %-19s  |  %s",
              (unsigned)((e->digit_count + 1) / 2), e->used_at, preview);
    line[sizeof(line) - 1] = '\0';
    {
        RECT rInfo = { rc.left + S(334), rc.top, rc.right - S(8), rc.bottom };
        SetTextColor(dis->hDC, (e->status == KB_STATUS_BURNED) ? th->fg_btn_disabled : th->fg_text);
        DrawTextA(dis->hDC, line, -1, &rInfo, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }

    if (dis->itemState & ODS_FOCUS) DrawFocusRect(dis->hDC, &rc);
}

static int get_button_style(UINT id) {
    switch (id) {
        case ID_TAB_KB:        return (g_app.active_tab == 0) ? BSTYLE_TAB_ACTIVE : BSTYLE_TAB_INACTIVE;
        case ID_TAB_OTP:       return (g_app.active_tab == 1) ? BSTYLE_TAB_ACTIVE : BSTYLE_TAB_INACTIVE;
        case ID_TAB_RTTY:      return (g_app.active_tab == 2) ? BSTYLE_TAB_ACTIVE : BSTYLE_TAB_INACTIVE;
        case ID_BTN_KB_GEN:
        case ID_BTN_OTP_ENC:
        case ID_BTN_TX_START:  return BSTYLE_PRIMARY;
        case ID_BTN_KB_USE_NEXT:
        case ID_BTN_OTP_DEC:
        case ID_BTN_RX_START:  return BSTYLE_SUCCESS;
        case ID_BTN_KB_BURN:
        case ID_BTN_OTP_CLEAR:
        case ID_BTN_TX_STOP:
        case ID_BTN_RX_STOP:   return BSTYLE_DANGER;
        case ID_BTN_OTP_NEXT_KEY: return BSTYLE_TOGGLE_ON;
        case ID_BTN_KB_AUTOBURN:  return g_app.auto_burn_on_use ? BSTYLE_TOGGLE_ON : BSTYLE_NORMAL;
        case ID_BTN_UOS:          return g_app.uos_enabled ? BSTYLE_TOGGLE_ON : BSTYLE_NORMAL;
        case ID_BTN_REV:          return g_app.reverse_tones ? BSTYLE_TOGGLE_ON : BSTYLE_NORMAL;
        case ID_BTN_RX_AUTOLOG:   return g_app.autolog_enabled ? BSTYLE_TOGGLE_ON : BSTYLE_NORMAL;
        default:                  return BSTYLE_NORMAL;
    }
}

static void draw_hc_button(const DRAWITEMSTRUCT *dis) {
    const hc_theme_t *th = cur_theme();
    int style = get_button_style(dis->CtlID);
    int disabled = (dis->itemState & ODS_DISABLED) != 0;
    int pressed  = (dis->itemState & ODS_SELECTED) != 0;
    int focused  = (dis->itemState & ODS_FOCUS) != 0;
    int hovered  = (dis->hwndItem == g_app.hHoverBtn) && !disabled;
    COLORREF bg, fg, bdr; RECT rc = dis->rcItem; HBRUSH hb; HPEN hp, ho; char txt[128];

    if (disabled) { bg = th->bg_btn_disabled; fg = th->fg_btn_disabled; bdr = th->border_panel; }
    else if (style == BSTYLE_TAB_ACTIVE) { bg = th->bg_primary; fg = th->fg_accent_text; bdr = th->border_focus; }
    else if (style == BSTYLE_TAB_INACTIVE) { bg = hovered ? th->bg_btn_hover : th->bg_btn; fg = th->fg_btn_text; bdr = th->border_btn; }
    else if (style == BSTYLE_PRIMARY) { bg = pressed ? RGB(0,82,158) : (hovered ? RGB(20,140,238) : th->bg_primary); fg = th->fg_accent_text; bdr = th->fg_text; }
    else if (style == BSTYLE_SUCCESS) { bg = pressed ? RGB(0,96,48) : (hovered ? RGB(10,168,90) : th->bg_success); fg = th->fg_accent_text; bdr = th->fg_text; }
    else if (style == BSTYLE_DANGER)  { bg = pressed ? RGB(140,18,18) : (hovered ? RGB(224,48,48) : th->bg_danger); fg = th->fg_accent_text; bdr = th->fg_text; }
    else if (style == BSTYLE_TOGGLE_ON) { bg = th->bg_toggle_on; fg = g_app.dark_mode ? RGB(0,0,0) : th->fg_accent_text; bdr = th->fg_text; }
    else { bg = pressed ? th->bg_btn_pressed : (hovered ? th->bg_btn_hover : th->bg_btn); fg = th->fg_btn_text; bdr = hovered ? th->fg_text : th->border_btn; }

    hb = CreateSolidBrush(bg); FillRect(dis->hDC, &rc, hb); DeleteObject(hb);
    hp = CreatePen(PS_SOLID, (focused || style == BSTYLE_TAB_ACTIVE) ? 2 : 1,
                   (focused || style == BSTYLE_TAB_ACTIVE) ? th->border_focus : bdr);
    ho = (HPEN)SelectObject(dis->hDC, hp);
    SelectObject(dis->hDC, GetStockObject(NULL_BRUSH));
    Rectangle(dis->hDC, rc.left, rc.top, rc.right, rc.bottom);
    SelectObject(dis->hDC, ho); DeleteObject(hp);

    GetWindowTextA(dis->hwndItem, txt, sizeof(txt));
    SetBkMode(dis->hDC, TRANSPARENT); SetTextColor(dis->hDC, fg);
    SelectObject(dis->hDC, g_app.hFontUIBold);
    if (pressed) OffsetRect(&rc, 1, 1);
    DrawTextA(dis->hDC, txt, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

static LRESULT CALLBACK prog_wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_ERASEBKGND) return 1;
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps); RECT rc;
        HDC m = CreateCompatibleDC(hdc); HBITMAP b, o; const hc_theme_t *th = cur_theme();
        double p = audio_tx_is_running(&g_app.tx) ? audio_tx_progress(&g_app.tx) : 0.0;
        HBRUSH hb; char lbl[32]; int fw;
        GetClientRect(hwnd, &rc); b = CreateCompatibleBitmap(hdc, rc.right, rc.bottom); o = (HBITMAP)SelectObject(m, b);
        hb = CreateSolidBrush(th->bg_edit); FillRect(m, &rc, hb); DeleteObject(hb);
        fw = (int)((rc.right - 4) * p + 0.5);
        if (fw > 0) { RECT rf = {2, 2, 2 + fw, rc.bottom - 2}; hb = CreateSolidBrush(th->bg_primary); FillRect(m, &rf, hb); DeleteObject(hb); }
        hb = CreateSolidBrush(th->border_btn); FrameRect(m, &rc, hb); DeleteObject(hb);
        SetBkMode(m, TRANSPARENT); SetTextColor(m, th->fg_text); SelectObject(m, g_app.hFontUIBold);
        _snprintf(lbl, sizeof(lbl), audio_tx_is_running(&g_app.tx) ? "TX: %d%%" : "IDLE", (int)(p * 100.0 + 0.5));
        DrawTextA(m, lbl, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        BitBlt(hdc, 0, 0, rc.right, rc.bottom, m, 0, 0, SRCCOPY);
        SelectObject(m, o); DeleteObject(b); DeleteDC(m); EndPaint(hwnd, &ps); return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

static LRESULT CALLBACK meter_wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_ERASEBKGND) return 1;
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps); RECT rc;
        HDC m = CreateCompatibleDC(hdc); HBITMAP b, o; const hc_theme_t *th = cur_theme();
        rx_telemetry_t t; int rx_on = audio_rx_is_running(&g_app.rx);
        int pad = S(6), bw = S(128), sw = S(58), lw = S(92), br, mid; HBRUSH hb;
        GetClientRect(hwnd, &rc);
        if (rx_on) audio_rx_get_telemetry(&g_app.rx, &t); else memset(&t, 0, sizeof(t));
        b = CreateCompatibleBitmap(hdc, rc.right, rc.bottom); o = (HBITMAP)SelectObject(m, b);
        hb = CreateSolidBrush(th->bg_edit); FillRect(m, &rc, hb); DeleteObject(hb);
        br = rc.right - bw - sw - pad * 3; if (br < pad + lw + S(30)) br = pad + lw + S(30);
        mid = rc.bottom / 2; SetBkMode(m, TRANSPARENT); SelectObject(m, g_app.hFontUIBold);
        {
            RECT rL = {pad, 2, pad + lw, mid}, rB = {pad + lw + 4, 4, br, mid - 2};
            double v = t.mark_env * 1.4; int w; if (v > 1.0) v = 1.0;
            SetTextColor(m, th->fg_mark); DrawTextA(m, "MARK 2125", -1, &rL, DT_LEFT|DT_VCENTER|DT_SINGLELINE);
            hb = CreateSolidBrush(th->border_panel); FrameRect(m, &rB, hb); DeleteObject(hb);
            w = (int)((rB.right - rB.left - 2) * v); if (w > 0) { RECT rF = {rB.left+1, rB.top+1, rB.left+1+w, rB.bottom-1}; hb = CreateSolidBrush(th->fg_mark); FillRect(m, &rF, hb); DeleteObject(hb); }
        }
        {
            RECT rL = {pad, mid, pad + lw, rc.bottom - 2}, rB = {pad + lw + 4, mid + 2, br, rc.bottom - 4};
            double v = t.space_env * 1.4; int w; if (v > 1.0) v = 1.0;
            SetTextColor(m, th->fg_space); DrawTextA(m, "SPACE 2295", -1, &rL, DT_LEFT|DT_VCENTER|DT_SINGLELINE);
            hb = CreateSolidBrush(th->border_panel); FrameRect(m, &rB, hb); DeleteObject(hb);
            w = (int)((rB.right - rB.left - 2) * v); if (w > 0) { RECT rF = {rB.left+1, rB.top+1, rB.left+1+w, rB.bottom-1}; hb = CreateSolidBrush(th->fg_space); FillRect(m, &rF, hb); DeleteObject(hb); }
        }
        {
            RECT rP = {br + pad, pad, br + pad + bw, rc.bottom - pad};
            hb = CreateSolidBrush(!rx_on ? th->bg_btn_disabled : (t.carrier_detect ? th->bg_success : th->bg_panel));
            FillRect(m, &rP, hb); DeleteObject(hb);
            hb = CreateSolidBrush(th->border_btn); FrameRect(m, &rP, hb); DeleteObject(hb);
            SetTextColor(m, !rx_on ? th->fg_btn_disabled : (t.carrier_detect ? th->fg_accent_text : th->fg_muted));
            DrawTextA(m, !rx_on ? "RX STOPPED" : (t.carrier_detect ? "CARRIER LOCK" : "LISTENING..."), -1, &rP, DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        }
        {
            RECT rS = {rc.right - pad - sw, pad, rc.right - pad, rc.bottom - pad};
            int f = (rx_on && t.shift_state == RTTY_SHIFT_FIGS);
            hb = CreateSolidBrush(f ? th->bg_toggle_on : th->bg_panel); FillRect(m, &rS, hb); DeleteObject(hb);
            hb = CreateSolidBrush(th->border_btn); FrameRect(m, &rS, hb); DeleteObject(hb);
            SetTextColor(m, f ? RGB(0,0,0) : th->fg_text);
            DrawTextA(m, f ? "FIGS" : "LTRS", -1, &rS, DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        }
        hb = CreateSolidBrush(th->border_btn); FrameRect(m, &rc, hb); DeleteObject(hb);
        BitBlt(hdc, 0, 0, rc.right, rc.bottom, m, 0, 0, SRCCOPY);
        SelectObject(m, o); DeleteObject(b); DeleteDC(m); EndPaint(hwnd, &ps); return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

/* =========================================================================
 * Layout & Tab Visibility
 * ========================================================================= */

static void show_arr(HWND *a, size_t n, int show) {
    size_t i; int cmd = show ? SW_SHOW : SW_HIDE;
    for (i = 0; i < n; ++i) if (a[i]) ShowWindow(a[i], cmd);
}

static void switch_tab(int tab_idx) {
    HWND kb_ctls[] = {
        g_app.hLblKbSec, g_app.hCmbKbSec, g_app.hLblKbGrp, g_app.hCmbKbGrp,
        g_app.hBtnKbGen, g_app.hBtnKbSplit, g_app.hBtnKbLoad, g_app.hBtnKbSave, g_app.hBtnKbPartner,
        g_app.hBtnKbUseNext, g_app.hBtnKbUseSel, g_app.hBtnKbSendRtty, g_app.hBtnKbExportC64,
        g_app.hBtnKbMarkUsed, g_app.hBtnKbBurn, g_app.hBtnKbAutoBurn, g_app.hLstKb
    };
    HWND otp_ctls[] = {
        g_app.hLblCb, g_app.hCmbCb, g_app.hBtnOtpNextKey, g_app.hBtnOtpEnc, g_app.hBtnOtpDec,
        g_app.hBtnOtpDemo, g_app.hBtnOtpClear, g_app.hBtnOtpSendCt, g_app.hBtnOtpSendKt,
        g_app.hBtnOtpLoadKt, g_app.hBtnOtpSaveKt, g_app.hBtnOtpLoadCt, g_app.hBtnOtpSaveCt,
        g_app.hBtnOtpFindKey, g_app.hEdtOtpCt, g_app.hEdtOtpPtNum, g_app.hEdtOtpPtEng, g_app.hEdtOtpKt
    };
    HWND rtty_ctls[] = {
        g_app.hLblOut, g_app.hCmbOut, g_app.hLblIn, g_app.hCmbIn, g_app.hBtnRefresh,
        g_app.hBtnUos, g_app.hBtnRev, g_app.hBtnTxLoad, g_app.hBtnTxStart, g_app.hBtnTxStop,
        g_app.hBtnTxWav, g_app.hBtnTxClear, g_app.hCtlTxProg, g_app.hEdtTx,
        g_app.hBtnRxStart, g_app.hBtnRxStop, g_app.hBtnRxWav, g_app.hBtnRxAutoLog,
        g_app.hBtnRxSave, g_app.hBtnRxClear, g_app.hBtnRxToCt, g_app.hBtnRxToKt,
        g_app.hCtlRxMeter, g_app.hLblSquelch, g_app.hSldSquelch, g_app.hEdtRx
    };
    g_app.active_tab = (tab_idx < 0 || tab_idx > 2) ? 0 : tab_idx;
    show_arr(kb_ctls,   sizeof(kb_ctls)/sizeof(kb_ctls[0]),     g_app.active_tab == 0);
    show_arr(otp_ctls,  sizeof(otp_ctls)/sizeof(otp_ctls[0]),   g_app.active_tab == 1);
    show_arr(rtty_ctls, sizeof(rtty_ctls)/sizeof(rtty_ctls[0]), g_app.active_tab == 2);
    update_button_states();
    RedrawWindow(g_app.hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

static void layout_controls(int cw, int ch) {
    int pad = S(10), gap = S(7), hdr_h = S(46), sb_h = S(28), btn_h = S(30);
    int top_y = hdr_h + pad, bot_y = ch - sb_h - pad;
    if (cw < 500 || ch < 400) return;

    /* Header */
    SetRect(&g_app.rcHeader, 0, 0, cw, hdr_h);
    {
        int by = (hdr_h - S(30)) / 2;
        int tx = S(226), rx = cw - pad;
        MoveWindow(g_app.hTabKb,   tx, by, S(146), S(30), TRUE); tx += S(146) + gap;
        MoveWindow(g_app.hTabOtp,  tx, by, S(162), S(30), TRUE); tx += S(162) + gap;
        MoveWindow(g_app.hTabRtty, tx, by, S(168), S(30), TRUE);

        rx -= S(74); MoveWindow(g_app.hBtnFont,  rx, by, S(74),  S(30), TRUE);
        rx -= (gap + S(120)); MoveWindow(g_app.hBtnTheme, rx, by, S(120), S(30), TRUE);
        rx -= (gap + S(86));  MoveWindow(g_app.hBtnRef,   rx, by, S(86),  S(30), TRUE);
    }

    /* -------- TAB 1: KEY BOOK LAYOUT -------- */
    {
        int bar_h = S(82), x, y1 = top_y + S(8), y2 = y1 + btn_h + S(8);
        SetRect(&g_app.rcKbBar, pad, top_y, cw - pad, top_y + bar_h);

        x = pad + S(10);
        MoveWindow(g_app.hLblKbSec, x, y1 + S(6), S(62), S(20), TRUE); x += S(64);
        MoveWindow(g_app.hCmbKbSec, x, y1 + S(3), S(74), S(180), TRUE); x += S(74) + gap;
        MoveWindow(g_app.hLblKbGrp, x, y1 + S(6), S(82), S(20), TRUE); x += S(84);
        MoveWindow(g_app.hCmbKbGrp, x, y1 + S(3), S(110), S(180), TRUE); x += S(110) + gap;
        MoveWindow(g_app.hBtnKbGen,     x, y1, S(142), btn_h, TRUE); x += S(142) + gap;
        MoveWindow(g_app.hBtnKbSplit,   x, y1, S(144), btn_h, TRUE); x += S(144) + gap;
        MoveWindow(g_app.hBtnKbLoad,    x, y1, S(104), btn_h, TRUE); x += S(104) + gap;
        MoveWindow(g_app.hBtnKbSave,    x, y1, S(104), btn_h, TRUE); x += S(104) + gap;
        MoveWindow(g_app.hBtnKbPartner, cw - pad - S(10) - S(156), y1, S(156), btn_h, TRUE);

        x = pad + S(10);
        MoveWindow(g_app.hBtnKbUseNext,   x, y2, S(196), btn_h, TRUE); x += S(196) + gap;
        MoveWindow(g_app.hBtnKbUseSel,    x, y2, S(142), btn_h, TRUE); x += S(142) + gap;
        MoveWindow(g_app.hBtnKbSendRtty,  x, y2, S(152), btn_h, TRUE); x += S(152) + gap;
        MoveWindow(g_app.hBtnKbExportC64, x, y2, S(136), btn_h, TRUE); x += S(136) + gap;
        MoveWindow(g_app.hBtnKbAutoBurn,  x, y2, S(124), btn_h, TRUE); x += S(124) + gap;
        MoveWindow(g_app.hBtnKbMarkUsed,  cw - pad - S(10) - S(128) - gap - S(102), y2, S(102), btn_h, TRUE);
        MoveWindow(g_app.hBtnKbBurn,      cw - pad - S(10) - S(128), y2, S(128), btn_h, TRUE);

        SetRect(&g_app.rcKbListPanel, pad, g_app.rcKbBar.bottom + gap, cw - pad, bot_y);
        SetRect(&g_app.rcKbSummary, g_app.rcKbListPanel.left + S(10), g_app.rcKbListPanel.top + S(6),
                g_app.rcKbListPanel.right - S(10), g_app.rcKbListPanel.top + S(30));
        MoveWindow(g_app.hLstKb,
                   g_app.rcKbListPanel.left + S(8),
                   g_app.rcKbListPanel.top + S(36),
                   (g_app.rcKbListPanel.right - g_app.rcKbListPanel.left) - S(16),
                   (g_app.rcKbListPanel.bottom - g_app.rcKbListPanel.top) - S(44), TRUE);
    }

    /* -------- TAB 2: OTP WORKBENCH LAYOUT -------- */
    {
        int bar_h = S(82), x, y1 = top_y + S(8), y2 = y1 + btn_h + S(8);
        int cols_top, cols_h, col_w, mid_split, col_hdr = S(26);
        SetRect(&g_app.rcOtpBar, pad, top_y, cw - pad, top_y + bar_h);

        x = pad + S(10);
        MoveWindow(g_app.hLblCb, x, y1 + S(6), S(90), S(20), TRUE); x += S(92);
        MoveWindow(g_app.hCmbCb, x, y1 + S(3), S(226), S(220), TRUE); x += S(226) + gap;
        MoveWindow(g_app.hBtnOtpNextKey, x, y1, S(136), btn_h, TRUE); x += S(136) + gap;
        MoveWindow(g_app.hBtnOtpEnc,     x, y1, S(132), btn_h, TRUE); x += S(132) + gap;
        MoveWindow(g_app.hBtnOtpDec,     x, y1, S(132), btn_h, TRUE); x += S(132) + gap;
        MoveWindow(g_app.hBtnOtpDemo,    x, y1, S(94),  btn_h, TRUE);
        MoveWindow(g_app.hBtnOtpClear,   cw - pad - S(10) - S(98), y1, S(98), btn_h, TRUE);

        x = pad + S(10);
        MoveWindow(g_app.hBtnOtpSendCt,  x, y2, S(148), btn_h, TRUE); x += S(148) + gap;
        MoveWindow(g_app.hBtnOtpSendKt,  x, y2, S(132), btn_h, TRUE); x += S(132) + gap;
        MoveWindow(g_app.hBtnOtpFindKey, x, y2, S(128), btn_h, TRUE); x += S(128) + gap;
        MoveWindow(g_app.hBtnOtpLoadKt,  x, y2, S(96),  btn_h, TRUE); x += S(96)  + gap;
        MoveWindow(g_app.hBtnOtpSaveKt,  x, y2, S(96),  btn_h, TRUE); x += S(96)  + gap;
        MoveWindow(g_app.hBtnOtpLoadCt,  x, y2, S(106), btn_h, TRUE); x += S(106) + gap;
        MoveWindow(g_app.hBtnOtpSaveCt,  x, y2, S(106), btn_h, TRUE); x += S(106) + gap;
        SetRect(&g_app.rcOtpKeyBadge, x, y2, cw - pad - S(10), y2 + btn_h);

        cols_top = g_app.rcOtpBar.bottom + gap;
        cols_h   = bot_y - cols_top;
        col_w    = (cw - pad * 2 - gap * 2) / 3;
        mid_split = cols_h / 2;

        SetRect(&g_app.rcOtpColL, pad, cols_top, pad + col_w, bot_y);
        SetRect(&g_app.rcOtpColMTop, g_app.rcOtpColL.right + gap, cols_top,
                g_app.rcOtpColL.right + gap + col_w, cols_top + mid_split - gap / 2);
        SetRect(&g_app.rcOtpColMBot, g_app.rcOtpColMTop.left, g_app.rcOtpColMTop.bottom + gap,
                g_app.rcOtpColMTop.right, bot_y);
        SetRect(&g_app.rcOtpColR, g_app.rcOtpColMTop.right + gap, cols_top, cw - pad, bot_y);

        MoveWindow(g_app.hEdtOtpCt, g_app.rcOtpColL.left + S(6), g_app.rcOtpColL.top + col_hdr,
                   (g_app.rcOtpColL.right - g_app.rcOtpColL.left) - S(12),
                   (g_app.rcOtpColL.bottom - g_app.rcOtpColL.top) - col_hdr - S(6), TRUE);
        MoveWindow(g_app.hEdtOtpPtNum, g_app.rcOtpColMTop.left + S(6), g_app.rcOtpColMTop.top + col_hdr,
                   (g_app.rcOtpColMTop.right - g_app.rcOtpColMTop.left) - S(12),
                   (g_app.rcOtpColMTop.bottom - g_app.rcOtpColMTop.top) - col_hdr - S(6), TRUE);
        MoveWindow(g_app.hEdtOtpPtEng, g_app.rcOtpColMBot.left + S(6), g_app.rcOtpColMBot.top + col_hdr,
                   (g_app.rcOtpColMBot.right - g_app.rcOtpColMBot.left) - S(12),
                   (g_app.rcOtpColMBot.bottom - g_app.rcOtpColMBot.top) - col_hdr - S(6), TRUE);
        MoveWindow(g_app.hEdtOtpKt, g_app.rcOtpColR.left + S(6), g_app.rcOtpColR.top + col_hdr,
                   (g_app.rcOtpColR.right - g_app.rcOtpColR.left) - S(12),
                   (g_app.rcOtpColR.bottom - g_app.rcOtpColR.top) - col_hdr - S(6), TRUE);
    }

    /* -------- TAB 3: RTTY MODEM LAYOUT -------- */
    {
        int dev_y = top_y, lbl_w = S(52), ref_w = S(76), uos_w = S(78), rev_w = S(78);
        int avail = cw - pad * 2 - lbl_w * 2 - ref_w - uos_w - rev_w - gap * 6;
        int cmb_w = (avail / 2 > S(110)) ? (avail / 2) : S(110);
        int x = pad, body_top, body_h, tx_h, ix, iw;

        MoveWindow(g_app.hLblOut, x, dev_y + S(5), lbl_w, S(20), TRUE); x += lbl_w + 4;
        MoveWindow(g_app.hCmbOut, x, dev_y + S(2), cmb_w, S(220), TRUE); x += cmb_w + gap;
        MoveWindow(g_app.hLblIn,  x, dev_y + S(5), lbl_w, S(20), TRUE); x += lbl_w + 4;
        MoveWindow(g_app.hCmbIn,  x, dev_y + S(2), cmb_w, S(220), TRUE); x += cmb_w + gap;
        MoveWindow(g_app.hBtnRefresh, x, dev_y, ref_w, S(28), TRUE); x += ref_w + gap;
        MoveWindow(g_app.hBtnUos,     x, dev_y, uos_w, S(28), TRUE);
        MoveWindow(g_app.hBtnRev, cw - pad - rev_w, dev_y, rev_w, S(28), TRUE);

        body_top = dev_y + S(34); body_h = bot_y - body_top; tx_h = (body_h - gap) * 42 / 100;
        SetRect(&g_app.rcTxPanel, pad, body_top, cw - pad, body_top + tx_h);
        ix = g_app.rcTxPanel.left + pad; iw = (g_app.rcTxPanel.right - g_app.rcTxPanel.left) - pad * 2;
        {
            int py = g_app.rcTxPanel.top + S(8), pw = S(168), bx = ix, ry = py + S(28), ey = ry + btn_h + gap;
            SetRect(&g_app.rcTxStats, ix, py, ix + iw - pw - gap, py + S(22));
            MoveWindow(g_app.hCtlTxProg, ix + iw - pw, py, pw, S(22), TRUE);
            MoveWindow(g_app.hBtnTxLoad,  bx, ry, S(130), btn_h, TRUE); bx += S(130) + gap;
            MoveWindow(g_app.hBtnTxStart, bx, ry, S(134), btn_h, TRUE); bx += S(134) + gap;
            MoveWindow(g_app.hBtnTxStop,  bx, ry, S(84),  btn_h, TRUE); bx += S(84)  + gap;
            MoveWindow(g_app.hBtnTxWav,   bx, ry, S(132), btn_h, TRUE);
            MoveWindow(g_app.hBtnTxClear, ix + iw - S(78), ry, S(78), btn_h, TRUE);
            MoveWindow(g_app.hEdtTx, ix, ey, iw, (g_app.rcTxPanel.bottom - pad - ey > 36) ? (g_app.rcTxPanel.bottom - pad - ey) : 36, TRUE);
        }

        SetRect(&g_app.rcRxPanel, pad, g_app.rcTxPanel.bottom + gap, cw - pad, bot_y);
        {
            int py = g_app.rcRxPanel.top + S(8), bx = ix, ry = py + S(26), my = ry + btn_h + gap, mh = S(44), ey = my + mh + gap;
            int sql = S(98), sqs = S(138);
            SetRect(&g_app.rcRxInfo, ix, py, ix + iw, py + S(22));
            MoveWindow(g_app.hBtnRxStart,   bx, ry, S(114), btn_h, TRUE); bx += S(114) + gap;
            MoveWindow(g_app.hBtnRxStop,    bx, ry, S(76),  btn_h, TRUE); bx += S(76)  + gap;
            MoveWindow(g_app.hBtnRxWav,     bx, ry, S(128), btn_h, TRUE); bx += S(128) + gap;
            MoveWindow(g_app.hBtnRxAutoLog, bx, ry, S(142), btn_h, TRUE); bx += S(142) + gap;
            MoveWindow(g_app.hBtnRxSave,    bx, ry, S(134), btn_h, TRUE); bx += S(134) + gap;
            MoveWindow(g_app.hBtnRxToCt,    bx, ry, S(156), btn_h, TRUE); bx += S(156) + gap;
            MoveWindow(g_app.hBtnRxToKt,    bx, ry, S(152), btn_h, TRUE);
            MoveWindow(g_app.hBtnRxClear,   ix + iw - S(70), ry, S(70), btn_h, TRUE);

            MoveWindow(g_app.hCtlRxMeter, ix, my, iw - sql - sqs - gap * 2, mh, TRUE);
            MoveWindow(g_app.hLblSquelch, ix + iw - sql - sqs - gap, my + S(12), sql, S(20), TRUE);
            MoveWindow(g_app.hSldSquelch, ix + iw - sqs, my + S(8), sqs, S(28), TRUE);
            MoveWindow(g_app.hEdtRx, ix, ey, iw, (g_app.rcRxPanel.bottom - pad - ey > 44) ? (g_app.rcRxPanel.bottom - pad - ey) : 44, TRUE);
        }
    }

    SetRect(&g_app.rcStatusBar, 0, ch - sb_h, cw, ch);
    InvalidateRect(g_app.hwnd, NULL, TRUE);
}

/* =========================================================================
 * Main Window Painting
 * ========================================================================= */

static void draw_panel(HDC hdc, const RECT *r, const char *title, COLORREF col) {
    RECT rH = { r->left + S(8), r->top + S(3), r->right - S(8), r->top + S(24) };
    FillRect(hdc, r, g_app.hBrPanel);
    Rectangle(hdc, r->left, r->top, r->right, r->bottom);
    if (title) {
        SetTextColor(hdc, col);
        SelectObject(hdc, g_app.hFontUIBold);
        DrawTextA(hdc, title, -1, &rH, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
}

static void paint_main(HWND hwnd) {
    PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps);
    const hc_theme_t *th = cur_theme(); RECT rcC; HBRUSH hb; HPEN hp, ho;
    size_t av, tx, rx, bn;

    GetClientRect(hwnd, &rcC);
    FillRect(hdc, &rcC, g_app.hBrWindow);
    kb_count_stats(&g_app.kb, &av, &tx, &rx, &bn);

    hb = CreateSolidBrush(th->bg_status); FillRect(hdc, &g_app.rcHeader, hb); DeleteObject(hb);
    hp = CreatePen(PS_SOLID, 2, th->border_panel); ho = (HPEN)SelectObject(hdc, hp);
    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    MoveToEx(hdc, 0, g_app.rcHeader.bottom - 1, NULL); LineTo(hdc, rcC.right, g_app.rcHeader.bottom - 1);

    SetBkMode(hdc, TRANSPARENT); SetTextColor(hdc, th->fg_text); SelectObject(hdc, g_app.hFontTitle);
    { RECT rT = { S(12), 0, S(222), g_app.rcHeader.bottom }; DrawTextA(hdc, "OTP + RTTY + KEY TRACKER", -1, &rT, DT_LEFT|DT_VCENTER|DT_SINGLELINE); }

    if (g_app.active_tab == 0) {
        char sum[320];
        draw_panel(hdc, &g_app.rcKbBar, NULL, th->fg_text);
        draw_panel(hdc, &g_app.rcKbListPanel, NULL, th->fg_text);
        _snprintf(sum, sizeof(sum),
            "BOOK: %s   |   AVAILABLE: %u   |   USED_TX: %u   |   USED_RX: %u   |   BURNED: %u   |   FILE: %s   (Double-click a row to load into OTP)",
            g_app.kb.book_id[0] ? g_app.kb.book_id : "(none)",
            (unsigned)av, (unsigned)tx, (unsigned)rx, (unsigned)bn,
            g_app.kb.file_path[0] ? g_app.kb.file_path : "UNSAVED (Click Save Key Book for auto-save)");
        sum[sizeof(sum) - 1] = '\0';
        SetTextColor(hdc, th->fg_plain_eng); SelectObject(hdc, g_app.hFontUIBold);
        DrawTextA(hdc, sum, -1, &g_app.rcKbSummary, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    } else if (g_app.active_tab == 1) {
        char lbl[160], badge[96];
        COLORREF b_bg = th->bg_panel, b_fg = th->fg_text;
        int kb_idx = g_app.active_key_id[0] ? kb_find_by_id(&g_app.kb, g_app.active_key_id) : -1;

        draw_panel(hdc, &g_app.rcOtpBar, NULL, th->fg_text);

        /* Active Key ID Status Pill inside OTP Toolbar */
        if (kb_idx >= 0) {
            kb_status_t st = g_app.kb.entries[kb_idx].status;
            _snprintf(badge, sizeof(badge), "KEY: %s [%s]", g_app.active_key_id, kb_status_name(st));
            b_bg = (st == KB_STATUS_AVAILABLE) ? th->bg_success :
                   (st == KB_STATUS_USED_TX ? th->bg_danger : th->bg_toggle_on);
            b_fg = (st == KB_STATUS_USED_RX && g_app.dark_mode) ? RGB(0,0,0) : th->fg_accent_text;
        } else if (g_app.active_key_id[0]) {
            _snprintf(badge, sizeof(badge), "KEY: %s [EXTERNAL]", g_app.active_key_id);
            b_bg = th->bg_toggle_on; b_fg = g_app.dark_mode ? RGB(0,0,0) : th->fg_accent_text;
        } else {
            strcpy(badge, "KEY: CUSTOM / UNTRACKED");
        }
        badge[sizeof(badge) - 1] = '\0';
        hb = CreateSolidBrush(b_bg); FillRect(hdc, &g_app.rcOtpKeyBadge, hb); DeleteObject(hb);
        hb = CreateSolidBrush(th->border_btn); FrameRect(hdc, &g_app.rcOtpKeyBadge, hb); DeleteObject(hb);
        SetTextColor(hdc, b_fg); SelectObject(hdc, g_app.hFontUIBold);
        DrawTextA(hdc, badge, -1, &g_app.rcOtpKeyBadge, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

        if (g_app.cipher_key_id[0])
            _snprintf(lbl, sizeof(lbl), "CIPHERTEXT (NUM)  [%u grp | KEY-ID: %s]", (unsigned)((g_app.ct_len+1)/2), g_app.cipher_key_id);
        else
            _snprintf(lbl, sizeof(lbl), "CIPHERTEXT (NUM)  [%u grp]", (unsigned)((g_app.ct_len+1)/2));
        draw_panel(hdc, &g_app.rcOtpColL, lbl, th->fg_cipher);

        _snprintf(lbl, sizeof(lbl), "PLAINTEXT (NUM - %s)  [%u grp]", otp_cb_tag(g_app.cb), (unsigned)((g_app.pt_len+1)/2));
        draw_panel(hdc, &g_app.rcOtpColMTop, lbl, th->fg_plain_num);

        _snprintf(lbl, sizeof(lbl), "PLAIN ENGLISH (%s)  -  TYPE HERE", otp_cb_tag(g_app.cb));
        draw_panel(hdc, &g_app.rcOtpColMBot, lbl, th->fg_plain_eng);

        _snprintf(lbl, sizeof(lbl), "KEYTEXT (NUM)  [%u grp%s%s]",
                  (unsigned)((g_app.kt_len+1)/2),
                  g_app.active_key_id[0] ? " | " : "",
                  g_app.active_key_id[0] ? g_app.active_key_id : "");
        draw_panel(hdc, &g_app.rcOtpColR, lbl, th->fg_key);
    } else {
        char hdr[320];
        draw_panel(hdc, &g_app.rcTxPanel, NULL, th->fg_text);
        draw_panel(hdc, &g_app.rcRxPanel, NULL, th->fg_text);
        {
            int len = GetWindowTextLengthA(g_app.hEdtTx);
            _snprintf(hdr, sizeof(hdr), "TRANSMIT (TX)  -  45.45 Baud RTTY (2125M / 2295S)    [%d chars, ~%.1fs]",
                      len, len ? (0.60 + len * 0.175) : 0.0);
            SetTextColor(hdc, th->fg_mark); SelectObject(hdc, g_app.hFontUIBold);
            DrawTextA(hdc, hdr, -1, &g_app.rcTxStats, DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
        }
        {
            _snprintf(hdr, sizeof(hdr), "RECEIVE (RX)  -  Live / WAV Decoder    [Decoded: %u chars%s%s]",
                      (unsigned)g_app.rx_total_chars,
                      g_app.autolog_enabled ? "  |  AUTO-LOG: " : "",
                      g_app.autolog_enabled ? g_app.autolog_path : "");
            SetTextColor(hdc, th->fg_carrier); SelectObject(hdc, g_app.hFontUIBold);
            DrawTextA(hdc, hdr, -1, &g_app.rcRxInfo, DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
        }
    }

    /* Status Bar */
    hb = CreateSolidBrush(th->bg_status); FillRect(hdc, &g_app.rcStatusBar, hb); DeleteObject(hb);
    MoveToEx(hdc, 0, g_app.rcStatusBar.top, NULL); LineTo(hdc, rcC.right, g_app.rcStatusBar.top);
    SelectObject(hdc, g_app.hFontUI); SetTextColor(hdc, th->fg_text);
    {
        RECT rL = g_app.rcStatusBar, rR = g_app.rcStatusBar;
        char rtxt[180];
        rL.left += S(12); rL.right -= S(420); rR.right -= S(12);
        DrawTextA(hdc, g_app.status_msg, -1, &rL, DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
        _snprintf(rtxt, sizeof(rtxt), "Book:%s (%u/%u avail)  |  P:%04u K:%04u C:%04u  |  %s",
                  g_app.kb.book_id[0] ? g_app.kb.book_id : "-",
                  (unsigned)av, (unsigned)g_app.kb.count,
                  (unsigned)((g_app.pt_len+1)/2), (unsigned)((g_app.kt_len+1)/2), (unsigned)((g_app.ct_len+1)/2),
                  otp_cb_tag(g_app.cb));
        SetTextColor(hdc, th->fg_muted);
        DrawTextA(hdc, rtxt, -1, &rR, DT_RIGHT|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
    }

    SelectObject(hdc, ho); DeleteObject(hp);
    EndPaint(hwnd, &ps);
}

/* =========================================================================
 * Main Window Procedure & Entry Point
 * ========================================================================= */

static HWND mk_btn(HWND p, UINT id, const char *txt) {
    return CreateWindowExA(0, "BUTTON", txt, WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
                           0, 0, 100, 30, p, (HMENU)(UINT_PTR)id, g_app.hInst, NULL);
}
static HWND mk_edit(HWND p, UINT id, int ro) {
    HWND h = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "",
        WS_CHILD|WS_VISIBLE|WS_TABSTOP|WS_VSCROLL|ES_MULTILINE|ES_AUTOVSCROLL|(ro ? ES_READONLY : ES_WANTRETURN),
        0, 0, 200, 100, p, (HMENU)(UINT_PTR)id, g_app.hInst, NULL);
    SendMessageA(h, EM_SETLIMITTEXT, 262144, 0);
    return h;
}

static LRESULT CALLBACK main_wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            int i;
            const char *sec_opts[] = { "10", "25", "50", "100", "250", "500" };
            const char *grp_opts[] = { "64", "128", "256", "512", "1024", "2048 (C64 Max)" };
            g_app.hwnd = hwnd;
            DragAcceptFiles(hwnd, TRUE);
            kb_init(&g_app.kb);
            audio_tx_init(&g_app.tx, hwnd, WM_APP_TX_DONE);
            audio_rx_init(&g_app.rx);

            /* Header */
            g_app.hTabKb    = mk_btn(hwnd, ID_TAB_KB,    "1. KEY BOOK");
            g_app.hTabOtp   = mk_btn(hwnd, ID_TAB_OTP,   "2. OTP WORKBENCH");
            g_app.hTabRtty  = mk_btn(hwnd, ID_TAB_RTTY,  "3. RTTY MODEM");
            g_app.hBtnRef   = mk_btn(hwnd, ID_BTN_REF,   "Table Ref");
            g_app.hBtnTheme = mk_btn(hwnd, ID_BTN_THEME, "Theme: Dark HC");
            g_app.hBtnFont  = mk_btn(hwnd, ID_BTN_FONT,  "Font: L");

            /* Tab 1: Key Book */
            g_app.hLblKbSec = CreateWindowExA(0, "STATIC", "Sections:", WS_CHILD|SS_LEFT, 0,0,60,20, hwnd, NULL, g_app.hInst, NULL);
            g_app.hCmbKbSec = CreateWindowExA(0, "COMBOBOX", "", WS_CHILD|WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL, 0,0,70,180, hwnd, (HMENU)ID_CMB_KB_SECTIONS, g_app.hInst, NULL);
            for (i = 0; i < 6; ++i) SendMessageA(g_app.hCmbKbSec, CB_ADDSTRING, 0, (LPARAM)sec_opts[i]);
            SendMessageA(g_app.hCmbKbSec, CB_SETCURSEL, 1, 0); /* 25 */

            g_app.hLblKbGrp = CreateWindowExA(0, "STATIC", "Groups/Key:", WS_CHILD|SS_LEFT, 0,0,80,20, hwnd, NULL, g_app.hInst, NULL);
            g_app.hCmbKbGrp = CreateWindowExA(0, "COMBOBOX", "", WS_CHILD|WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL, 0,0,100,180, hwnd, (HMENU)ID_CMB_KB_GROUPS, g_app.hInst, NULL);
            for (i = 0; i < 6; ++i) SendMessageA(g_app.hCmbKbGrp, CB_ADDSTRING, 0, (LPARAM)grp_opts[i]);
            SendMessageA(g_app.hCmbKbGrp, CB_SETCURSEL, 1, 0); /* 128 */

            g_app.hBtnKbGen       = mk_btn(hwnd, ID_BTN_KB_GEN,        "Generate Key Book");
            g_app.hBtnKbSplit     = mk_btn(hwnd, ID_BTN_KB_SPLIT,      "Split Raw Key File...");
            g_app.hBtnKbLoad      = mk_btn(hwnd, ID_BTN_KB_LOAD,       "Load Book...");
            g_app.hBtnKbSave      = mk_btn(hwnd, ID_BTN_KB_SAVE,       "Save Book...");
            g_app.hBtnKbPartner   = mk_btn(hwnd, ID_BTN_KB_PARTNER,    "Export Partner Copy...");
            g_app.hBtnKbUseNext   = mk_btn(hwnd, ID_BTN_KB_USE_NEXT,   "Use Next AVAILABLE -> OTP");
            g_app.hBtnKbUseSel    = mk_btn(hwnd, ID_BTN_KB_USE_SEL,    "Load Selected -> OTP");
            g_app.hBtnKbSendRtty  = mk_btn(hwnd, ID_BTN_KB_SEND_RTTY,  "Send Selected -> RTTY");
            g_app.hBtnKbExportC64 = mk_btn(hwnd, ID_BTN_KB_EXPORT_C64, "Export C64 Key...");
            g_app.hBtnKbAutoBurn  = mk_btn(hwnd, ID_BTN_KB_AUTOBURN,   "Auto-Burn: OFF");
            g_app.hBtnKbMarkUsed  = mk_btn(hwnd, ID_BTN_KB_MARK_USED,  "Mark USED");
            g_app.hBtnKbBurn      = mk_btn(hwnd, ID_BTN_KB_BURN,       "Burn (Zero Key)");

            g_app.hLstKb = CreateWindowExA(WS_EX_CLIENTEDGE, "LISTBOX", "",
                WS_CHILD|WS_TABSTOP|WS_VSCROLL|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|LBS_NOTIFY|LBS_NOINTEGRALHEIGHT,
                0, 0, 800, 400, hwnd, (HMENU)ID_LST_KEYBOOK, g_app.hInst, NULL);

            /* Tab 2: OTP Workbench */
            g_app.hLblCb = CreateWindowExA(0, "STATIC", "Checkerboard:", WS_CHILD|SS_LEFT, 0,0,90,20, hwnd, NULL, g_app.hInst, NULL);
            g_app.hCmbCb = CreateWindowExA(0, "COMBOBOX", "", WS_CHILD|WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL, 0,0,220,200, hwnd, (HMENU)ID_CMB_CB, g_app.hInst, NULL);
            for (i = 0; i < OTP_CB_COUNT; ++i) SendMessageA(g_app.hCmbCb, CB_ADDSTRING, 0, (LPARAM)otp_cb_name((otp_checkerboard_t)i));
            SendMessageA(g_app.hCmbCb, CB_SETCURSEL, 0, 0);

            g_app.hBtnOtpNextKey = mk_btn(hwnd, ID_BTN_OTP_NEXT_KEY, "Next Unused Key");
            g_app.hBtnOtpEnc     = mk_btn(hwnd, ID_BTN_OTP_ENC,      "ENCRYPT (P + K)");
            g_app.hBtnOtpDec     = mk_btn(hwnd, ID_BTN_OTP_DEC,      "DECRYPT (C - K)");
            g_app.hBtnOtpDemo    = mk_btn(hwnd, ID_BTN_OTP_DEMO,     "C64 Demo");
            g_app.hBtnOtpClear   = mk_btn(hwnd, ID_BTN_OTP_CLEAR,    "Clear");
            g_app.hBtnOtpSendCt  = mk_btn(hwnd, ID_BTN_OTP_SEND_CT,  "Send Cipher -> RTTY");
            g_app.hBtnOtpSendKt  = mk_btn(hwnd, ID_BTN_OTP_SEND_KT,  "Send Key -> RTTY");
            g_app.hBtnOtpFindKey = mk_btn(hwnd, ID_BTN_OTP_FIND_KEY, "Find Key in Book");
            g_app.hBtnOtpLoadKt  = mk_btn(hwnd, ID_BTN_OTP_LOAD_KT,  "Load Key...");
            g_app.hBtnOtpSaveKt  = mk_btn(hwnd, ID_BTN_OTP_SAVE_KT,  "Save Key...");
            g_app.hBtnOtpLoadCt  = mk_btn(hwnd, ID_BTN_OTP_LOAD_CT,  "Load Cipher...");
            g_app.hBtnOtpSaveCt  = mk_btn(hwnd, ID_BTN_OTP_SAVE_CT,  "Save Cipher...");

            g_app.hEdtOtpCt    = mk_edit(hwnd, ID_EDT_OTP_CT, 0);
            g_app.hEdtOtpPtNum = mk_edit(hwnd, ID_EDT_OTP_PT_NUM, 1);
            g_app.hEdtOtpPtEng = mk_edit(hwnd, ID_EDT_OTP_PT_ENG, 0);
            g_app.hEdtOtpKt    = mk_edit(hwnd, ID_EDT_OTP_KT, 0);

            /* Tab 3: RTTY Modem */
            g_app.hLblOut = CreateWindowExA(0, "STATIC", "Output:", WS_CHILD|SS_LEFT, 0,0,50,20, hwnd, NULL, g_app.hInst, NULL);
            g_app.hCmbOut = CreateWindowExA(0, "COMBOBOX", "", WS_CHILD|WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL, 0,0,200,200, hwnd, (HMENU)ID_CMB_OUT, g_app.hInst, NULL);
            g_app.hLblIn  = CreateWindowExA(0, "STATIC", "Input:",  WS_CHILD|SS_LEFT, 0,0,50,20, hwnd, NULL, g_app.hInst, NULL);
            g_app.hCmbIn  = CreateWindowExA(0, "COMBOBOX", "", WS_CHILD|WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL, 0,0,200,200, hwnd, (HMENU)ID_CMB_IN, g_app.hInst, NULL);
            g_app.hBtnRefresh = mk_btn(hwnd, ID_BTN_REFRESH, "Refresh");
            g_app.hBtnUos     = mk_btn(hwnd, ID_BTN_UOS,     "UOS: ON");
            g_app.hBtnRev     = mk_btn(hwnd, ID_BTN_REV,     "REV: OFF");

            g_app.hBtnTxLoad  = mk_btn(hwnd, ID_BTN_TX_LOAD,  "Load .TXT...");
            g_app.hBtnTxStart = mk_btn(hwnd, ID_BTN_TX_START, "Transmit Audio");
            g_app.hBtnTxStop  = mk_btn(hwnd, ID_BTN_TX_STOP,  "Stop TX");
            g_app.hBtnTxWav   = mk_btn(hwnd, ID_BTN_TX_WAV,   "Save .WAV...");
            g_app.hBtnTxClear = mk_btn(hwnd, ID_BTN_TX_CLEAR, "Clear");
            g_app.hCtlTxProg  = CreateWindowExA(0, PROG_CLASS_NAME, "", WS_CHILD, 0,0,160,22, hwnd, (HMENU)ID_CTL_TX_PROG, g_app.hInst, NULL);
            g_app.hEdtTx      = mk_edit(hwnd, ID_EDT_TX, 0);

            g_app.hBtnRxStart   = mk_btn(hwnd, ID_BTN_RX_START,   "Start Live RX");
            g_app.hBtnRxStop    = mk_btn(hwnd, ID_BTN_RX_STOP,    "Stop RX");
            g_app.hBtnRxWav     = mk_btn(hwnd, ID_BTN_RX_WAV,     "Decode .WAV...");
            g_app.hBtnRxAutoLog = mk_btn(hwnd, ID_BTN_RX_AUTOLOG, "Auto-Log .TXT: OFF");
            g_app.hBtnRxSave    = mk_btn(hwnd, ID_BTN_RX_SAVE,    "Save Decoded...");
            g_app.hBtnRxToCt    = mk_btn(hwnd, ID_BTN_RX_TO_CT,   "Import RX -> Cipher");
            g_app.hBtnRxToKt    = mk_btn(hwnd, ID_BTN_RX_TO_KT,   "Import RX -> Key Book");
            g_app.hBtnRxClear   = mk_btn(hwnd, ID_BTN_RX_CLEAR,   "Clear");
            g_app.hCtlRxMeter   = CreateWindowExA(0, METER_CLASS_NAME, "", WS_CHILD, 0,0,400,44, hwnd, (HMENU)ID_CTL_RX_METER, g_app.hInst, NULL);
            g_app.hLblSquelch   = CreateWindowExA(0, "STATIC", "Squelch: 15%", WS_CHILD|SS_RIGHT, 0,0,90,20, hwnd, NULL, g_app.hInst, NULL);
            g_app.hSldSquelch   = CreateWindowExA(0, TRACKBAR_CLASSA, "", WS_CHILD|WS_TABSTOP|TBS_HORZ|TBS_NOTICKS, 0,0,140,28, hwnd, (HMENU)ID_SLD_SQUELCH, g_app.hInst, NULL);
            SendMessageA(g_app.hSldSquelch, TBM_SETRANGE, TRUE, MAKELONG(0, 100));
            SendMessageA(g_app.hSldSquelch, TBM_SETPOS, TRUE, g_app.squelch_pct);
            g_app.hEdtRx        = mk_edit(hwnd, ID_EDT_RX, 1);

            g_app.origEditProc = (WNDPROC)SetWindowLongPtrA(g_app.hEdtOtpCt, GWLP_WNDPROC, (LONG_PTR)edit_subclass_proc);
            SetWindowLongPtrA(g_app.hEdtOtpPtNum, GWLP_WNDPROC, (LONG_PTR)edit_subclass_proc);
            SetWindowLongPtrA(g_app.hEdtOtpPtEng, GWLP_WNDPROC, (LONG_PTR)edit_subclass_proc);
            SetWindowLongPtrA(g_app.hEdtOtpKt,    GWLP_WNDPROC, (LONG_PTR)edit_subclass_proc);
            SetWindowLongPtrA(g_app.hEdtTx,       GWLP_WNDPROC, (LONG_PTR)edit_subclass_proc);
            SetWindowLongPtrA(g_app.hEdtRx,       GWLP_WNDPROC, (LONG_PTR)edit_subclass_proc);

            rebuild_fonts_and_brushes();
            refresh_audio_devices();

            /* Generate a starter 25-section Key Book and load Key #1 into OTP */
            kb_generate_book(&g_app.kb, 25, 128);
            kb_refresh_listbox(0);
            kb_load_index_into_otp(0, 0);
            SetWindowTextA(g_app.hEdtOtpPtEng, "MEET AT HARBOR 09:30 WITH RADIO SET 4.");
            otp_sync_from_english();
            switch_tab(0);
            set_status("Starter 25-key Book generated! Save & Export Partner Copy, then click 'Use Next AVAILABLE -> OTP'.");

            SetTimer(hwnd, TIMER_UI_POLL, 40, NULL);
            return 0;
        }

        case WM_GETMINMAXINFO: {
            MINMAXINFO *mmi = (MINMAXINFO *)lParam;
            mmi->ptMinTrackSize.x = S(1100);
            mmi->ptMinTrackSize.y = S(680);
            return 0;
        }
        case WM_SIZE:       layout_controls(LOWORD(lParam), HIWORD(lParam)); return 0;
        case WM_ERASEBKGND: return 1;
        case WM_PAINT:      paint_main(hwnd); return 0;
        case WM_DRAWITEM: {
            const DRAWITEMSTRUCT *dis = (const DRAWITEMSTRUCT *)lParam;
            if (dis->CtlID == ID_LST_KEYBOOK) draw_keybook_row(dis);
            else draw_hc_button(dis);
            return TRUE;
        }
        case WM_SETCURSOR: {
            HWND hU = (HWND)wParam; char cls[32] = {0}; GetClassNameA(hU, cls, sizeof(cls));
            if (_stricmp(cls, "BUTTON") == 0) {
                if (g_app.hHoverBtn != hU) {
                    HWND prev = g_app.hHoverBtn; g_app.hHoverBtn = hU;
                    if (prev) InvalidateRect(prev, NULL, FALSE);
                    InvalidateRect(hU, NULL, FALSE);
                }
            } else if (g_app.hHoverBtn) {
                HWND prev = g_app.hHoverBtn; g_app.hHoverBtn = NULL;
                InvalidateRect(prev, NULL, FALSE);
            }
            break;
        }
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            HDC hdc = (HDC)wParam; HWND hC = (HWND)lParam; const hc_theme_t *th = cur_theme();
            if (hC == g_app.hEdtOtpCt)    { SetTextColor(hdc, th->fg_cipher);    SetBkColor(hdc, th->bg_edit); return (LRESULT)g_app.hBrEdit; }
            if (hC == g_app.hEdtOtpPtNum) { SetTextColor(hdc, th->fg_plain_num); SetBkColor(hdc, th->bg_edit); return (LRESULT)g_app.hBrEdit; }
            if (hC == g_app.hEdtOtpPtEng) { SetTextColor(hdc, th->fg_plain_eng); SetBkColor(hdc, th->bg_edit); return (LRESULT)g_app.hBrEdit; }
            if (hC == g_app.hEdtOtpKt)    { SetTextColor(hdc, th->fg_key);       SetBkColor(hdc, th->bg_edit); return (LRESULT)g_app.hBrEdit; }
            if (hC == g_app.hLstKb || hC == g_app.hEdtTx || hC == g_app.hEdtRx ||
                hC == g_app.hCmbCb || hC == g_app.hCmbKbSec || hC == g_app.hCmbKbGrp ||
                hC == g_app.hCmbOut || hC == g_app.hCmbIn) {
                SetTextColor(hdc, th->fg_edit); SetBkColor(hdc, th->bg_edit); return (LRESULT)g_app.hBrEdit;
            }
            SetTextColor(hdc, th->fg_text);
            if (hC == g_app.hLblKbSec || hC == g_app.hLblKbGrp || hC == g_app.hLblCb ||
                hC == g_app.hLblSquelch || hC == g_app.hSldSquelch) {
                SetBkColor(hdc, th->bg_panel); return (LRESULT)g_app.hBrPanel;
            }
            SetBkColor(hdc, th->bg_window); return (LRESULT)g_app.hBrWindow;
        }
        case WM_HSCROLL:
            if ((HWND)lParam == g_app.hSldSquelch) {
                char buf[32];
                g_app.squelch_pct = (int)SendMessageA(g_app.hSldSquelch, TBM_GETPOS, 0, 0);
                _snprintf(buf, sizeof(buf), "Squelch: %d%%", g_app.squelch_pct);
                SetWindowTextA(g_app.hLblSquelch, buf);
                audio_rx_set_params(&g_app.rx, g_app.reverse_tones, g_app.uos_enabled, (double)g_app.squelch_pct / 100.0);
            }
            return 0;

        case WM_DROPFILES: {
            HDROP hD = (HDROP)wParam; char path[MAX_PATH] = {0};
            if (DragQueryFileA(hD, 0, path, MAX_PATH) > 0) {
                const char *ext = strrchr(path, '.');
                if (ext && _stricmp(ext, ".wav") == 0) {
                    switch_tab(2);
                    if (!audio_rx_is_running(&g_app.rx)) rtty_decode_wav_path(path);
                } else {
                    /* Try loading as Key Book first; if not a Key Book, load into RTTY TX */
                    char err[128];
                    if (kb_load_file(&g_app.kb, path, err, sizeof(err))) {
                        kb_refresh_listbox(0);
                        switch_tab(0);
                        set_status("Loaded dropped Key Book file.");
                    } else {
                        size_t sz = 0; char *raw = read_entire_file(path, &sz);
                        if (raw) { SetWindowTextA(g_app.hEdtTx, raw); free(raw); switch_tab(2); set_status("Loaded dropped text into RTTY TX."); }
                    }
                }
            }
            DragFinish(hD);
            return 0;
        }

        case WM_COMMAND: {
            UINT id = LOWORD(wParam), code = HIWORD(wParam);
            if (!g_app.suppress_edit_events && code == EN_CHANGE) {
                if (id == ID_EDT_OTP_PT_ENG) { otp_sync_from_english();    return 0; }
                if (id == ID_EDT_OTP_KT)     { otp_sync_from_key_box();    return 0; }
                if (id == ID_EDT_OTP_CT)     { otp_sync_from_cipher_box(); return 0; }
                if (id == ID_EDT_TX)         { InvalidateRect(hwnd, &g_app.rcTxStats, FALSE); return 0; }
            }
            if (id == ID_LST_KEYBOOK && code == LBN_DBLCLK) {
                int sel = (int)SendMessageA(g_app.hLstKb, LB_GETCURSEL, 0, 0);
                kb_load_index_into_otp(sel, 1);
                return 0;
            }
            if (id == ID_CMB_CB && code == CBN_SELCHANGE) {
                int sel = (int)SendMessageA(g_app.hCmbCb, CB_GETCURSEL, 0, 0);
                if (sel >= 0 && sel < OTP_CB_COUNT) {
                    g_app.cb = (otp_checkerboard_t)sel;
                    otp_sync_from_english();
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }

            switch (id) {
                case ID_TAB_KB:    switch_tab(0); break;
                case ID_TAB_OTP:   switch_tab(1); break;
                case ID_TAB_RTTY:  switch_tab(2); break;
                case ID_BTN_REF:   MessageBoxA(hwnd, otp_cb_reference_text(g_app.cb), otp_cb_name(g_app.cb), MB_OK|MB_ICONINFORMATION); break;
                case ID_BTN_THEME: g_app.dark_mode = !g_app.dark_mode; rebuild_fonts_and_brushes(); update_button_states(); break;
                case ID_BTN_FONT:  g_app.font_size_idx = (g_app.font_size_idx + 1) % 3; rebuild_fonts_and_brushes(); update_button_states(); break;

                /* Key Book actions */
                case ID_BTN_KB_GEN:        kb_action_generate(); break;
                case ID_BTN_KB_SPLIT:      kb_action_split_raw_file(); break;
                case ID_BTN_KB_LOAD:       kb_action_load(); break;
                case ID_BTN_KB_SAVE:       kb_action_save(0); break;
                case ID_BTN_KB_PARTNER:    kb_action_save(1); break;
                case ID_BTN_KB_USE_NEXT:   kb_action_use_next_available(1); break;
                case ID_BTN_KB_USE_SEL:    kb_load_index_into_otp((int)SendMessageA(g_app.hLstKb, LB_GETCURSEL, 0, 0), 1); break;
                case ID_BTN_KB_SEND_RTTY:  kb_action_send_selected_rtty(); break;
                case ID_BTN_KB_EXPORT_C64: kb_action_export_selected_c64(); break;
                case ID_BTN_KB_AUTOBURN:
                    g_app.auto_burn_on_use = !g_app.auto_burn_on_use;
                    update_button_states();
                    set_status(g_app.auto_burn_on_use ? "Auto-Burn ON: key digits will be permanently zeroed immediately after use." : "Auto-Burn OFF: used keys are locked as USED_TX / USED_RX.");
                    break;
                case ID_BTN_KB_MARK_USED: {
                    int sel = (int)SendMessageA(g_app.hLstKb, LB_GETCURSEL, 0, 0);
                    if (kb_mark_used_tx(&g_app.kb, sel, 0)) { kb_refresh_listbox(1); set_status("Marked selected key section as USED_TX (locked from reuse)."); }
                    break;
                }
                case ID_BTN_KB_BURN: {
                    int sel = (int)SendMessageA(g_app.hLstKb, LB_GETCURSEL, 0, 0);
                    if (sel >= 0 && (size_t)sel < g_app.kb.count) {
                        if (MessageBoxA(hwnd, "Permanently zero (BURN) this key section's digits?", APP_TITLE, MB_YESNO|MB_ICONWARNING) == IDYES) {
                            kb_burn_entry(&g_app.kb, sel);
                            kb_refresh_listbox(1);
                            set_status("Burned & permanently zeroed selected key section.");
                        }
                    }
                    break;
                }

                /* OTP actions */
                case ID_BTN_OTP_NEXT_KEY: kb_action_use_next_available(0); break;
                case ID_BTN_OTP_ENC:      otp_action_encrypt(); break;
                case ID_BTN_OTP_DEC:      otp_action_decrypt(); break;
                case ID_BTN_OTP_DEMO:     otp_action_load_demo(); break;
                case ID_BTN_OTP_CLEAR:    otp_action_clear_all(); break;
                case ID_BTN_OTP_SEND_CT:  otp_send_to_rtty(OTP_ROLE_CT); break;
                case ID_BTN_OTP_SEND_KT:  otp_send_to_rtty(OTP_ROLE_KT); break;
                case ID_BTN_OTP_FIND_KEY: otp_sync_from_cipher_box(); otp_try_automatch_cipher_key(1); break;
                case ID_BTN_OTP_LOAD_KT:  otp_load_role_file(OTP_ROLE_KT); break;
                case ID_BTN_OTP_SAVE_KT:  otp_save_role_file(OTP_ROLE_KT); break;
                case ID_BTN_OTP_LOAD_CT:  otp_load_role_file(OTP_ROLE_CT); break;
                case ID_BTN_OTP_SAVE_CT:  otp_save_role_file(OTP_ROLE_CT); break;

                /* RTTY actions */
                case ID_BTN_REFRESH: refresh_audio_devices(); set_status("Refreshed audio devices."); break;
                case ID_BTN_UOS:
                    g_app.uos_enabled = !g_app.uos_enabled;
                    audio_rx_set_params(&g_app.rx, g_app.reverse_tones, g_app.uos_enabled, (double)g_app.squelch_pct/100.0);
                    update_button_states();
                    break;
                case ID_BTN_REV:
                    g_app.reverse_tones = !g_app.reverse_tones;
                    audio_rx_set_params(&g_app.rx, g_app.reverse_tones, g_app.uos_enabled, (double)g_app.squelch_pct/100.0);
                    update_button_states();
                    break;
                case ID_BTN_TX_LOAD: {
                    OPENFILENAMEA ofn; char path[MAX_PATH] = {0};
                    memset(&ofn, 0, sizeof(ofn)); ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = hwnd;
                    ofn.lpstrFilter = "Text Files (*.txt;*.seq)\0*.txt;*.seq\0All Files (*.*)\0*.*\0";
                    ofn.lpstrFile = path; ofn.nMaxFile = MAX_PATH; ofn.Flags = OFN_FILEMUSTEXIST|OFN_HIDEREADONLY;
                    if (GetOpenFileNameA(&ofn)) {
                        size_t sz = 0; char *raw = read_entire_file(path, &sz);
                        if (raw) { SetWindowTextA(g_app.hEdtTx, raw); free(raw); InvalidateRect(hwnd, &g_app.rcTxStats, FALSE); }
                    }
                    break;
                }
                case ID_BTN_TX_START: {
                    size_t len = 0; char *txt = get_edit_text(g_app.hEdtTx, &len); char err[256] = {0};
                    if (txt && len > 0 && audio_tx_start(&g_app.tx, sel_out_dev(), g_app.reverse_tones, txt, len, err, sizeof(err))) {
                        set_status("Transmitting 45.45 baud RTTY (2125M / 2295S)...");
                        update_button_states();
                    } else if (err[0]) MessageBoxA(hwnd, err, APP_TITLE, MB_ICONERROR);
                    free(txt);
                    break;
                }
                case ID_BTN_TX_STOP: audio_tx_stop(&g_app.tx); update_button_states(); InvalidateRect(g_app.hCtlTxProg, NULL, FALSE); break;
                case ID_BTN_TX_WAV: {
                    OPENFILENAMEA ofn; char path[MAX_PATH] = "rtty_output.wav";
                    size_t len = 0; char *txt = get_edit_text(g_app.hEdtTx, &len); char err[256] = {0};
                    if (txt && len > 0) {
                        memset(&ofn, 0, sizeof(ofn)); ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = hwnd;
                        ofn.lpstrFilter = "WAV Audio (*.wav)\0*.wav\0"; ofn.lpstrFile = path; ofn.nMaxFile = MAX_PATH;
                        ofn.lpstrDefExt = "wav"; ofn.Flags = OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST;
                        if (GetSaveFileNameA(&ofn)) {
                            if (wav_export_rtty(path, txt, len, RTTY_DEFAULT_SR, g_app.reverse_tones, err, sizeof(err)))
                                set_status("Exported 45.45 baud RTTY WAV.");
                            else MessageBoxA(hwnd, err, APP_TITLE, MB_ICONERROR);
                        }
                    }
                    free(txt);
                    break;
                }
                case ID_BTN_TX_CLEAR: SetWindowTextA(g_app.hEdtTx, ""); InvalidateRect(hwnd, &g_app.rcTxStats, FALSE); break;
                case ID_BTN_RX_START: {
                    char err[256] = {0};
                    if (audio_rx_start(&g_app.rx, sel_in_dev(), g_app.reverse_tones, g_app.uos_enabled, (double)g_app.squelch_pct/100.0, err, sizeof(err))) {
                        set_status("Listening on audio input for 45.45 baud RTTY...");
                        update_button_states();
                    } else MessageBoxA(hwnd, err, APP_TITLE, MB_ICONERROR);
                    break;
                }
                case ID_BTN_RX_STOP: audio_rx_stop(&g_app.rx); update_button_states(); InvalidateRect(g_app.hCtlRxMeter, NULL, FALSE); break;
                case ID_BTN_RX_WAV: {
                    OPENFILENAMEA ofn; char path[MAX_PATH] = {0};
                    memset(&ofn, 0, sizeof(ofn)); ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = hwnd;
                    ofn.lpstrFilter = "WAV Audio (*.wav)\0*.wav\0"; ofn.lpstrFile = path; ofn.nMaxFile = MAX_PATH;
                    ofn.Flags = OFN_FILEMUSTEXIST|OFN_HIDEREADONLY;
                    if (GetOpenFileNameA(&ofn)) rtty_decode_wav_path(path);
                    break;
                }
                case ID_BTN_RX_AUTOLOG:
                    if (g_app.autolog_enabled) {
                        if (g_app.autolog_fp) { fclose(g_app.autolog_fp); g_app.autolog_fp = NULL; }
                        g_app.autolog_enabled = 0; g_app.autolog_path[0] = '\0'; update_button_states();
                    } else {
                        OPENFILENAMEA ofn; char path[MAX_PATH] = "rtty_live_log.txt";
                        memset(&ofn, 0, sizeof(ofn)); ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = hwnd;
                        ofn.lpstrFilter = "Text Files (*.txt)\0*.txt\0"; ofn.lpstrFile = path; ofn.nMaxFile = MAX_PATH;
                        ofn.lpstrDefExt = "txt"; ofn.Flags = OFN_PATHMUSTEXIST;
                        if (GetSaveFileNameA(&ofn)) {
                            g_app.autolog_fp = fopen(path, "ab");
                            if (g_app.autolog_fp) { g_app.autolog_enabled = 1; strncpy(g_app.autolog_path, path, MAX_PATH-1); update_button_states(); }
                        }
                    }
                    break;
                case ID_BTN_RX_SAVE: {
                    OPENFILENAMEA ofn; char path[MAX_PATH] = "rtty_decoded.txt";
                    size_t len = 0; char *txt = get_edit_text(g_app.hEdtRx, &len);
                    memset(&ofn, 0, sizeof(ofn)); ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = hwnd;
                    ofn.lpstrFilter = "Text Files (*.txt)\0*.txt\0"; ofn.lpstrFile = path; ofn.nMaxFile = MAX_PATH;
                    ofn.lpstrDefExt = "txt"; ofn.Flags = OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST;
                    if (txt && GetSaveFileNameA(&ofn)) {
                        FILE *fp = fopen(path, "wb");
                        if (fp) { fwrite(txt, 1, len, fp); fclose(fp); set_status("Saved decoded RTTY text."); }
                    }
                    free(txt);
                    break;
                }
                case ID_BTN_RX_TO_CT: rtty_import_rx_to_otp(OTP_ROLE_CT); break;
                case ID_BTN_RX_TO_KT: rtty_import_rx_to_otp(OTP_ROLE_KT); break;
                case ID_BTN_RX_CLEAR: SetWindowTextA(g_app.hEdtRx, ""); g_app.rx_total_chars = 0; g_app.rx_last_was_cr = 0; InvalidateRect(hwnd, &g_app.rcRxInfo, FALSE); break;
            }
            return 0;
        }

        case WM_APP_TX_DONE:
            update_button_states();
            if (g_app.hCtlTxProg) InvalidateRect(g_app.hCtlTxProg, NULL, FALSE);
            set_status("RTTY transmission complete.");
            return 0;

        case WM_TIMER:
            if (wParam == TIMER_UI_POLL) {
                if (audio_tx_is_running(&g_app.tx) && g_app.hCtlTxProg) InvalidateRect(g_app.hCtlTxProg, NULL, FALSE);
                if (audio_rx_is_running(&g_app.rx)) {
                    char chunk[512]; size_t got = audio_rx_pop_chars(&g_app.rx, chunk, sizeof(chunk));
                    if (got > 0) { append_rx_chars(chunk, got); if (g_app.active_tab == 2) InvalidateRect(hwnd, &g_app.rcRxInfo, FALSE); }
                    if (g_app.active_tab == 2 && g_app.hCtlRxMeter) InvalidateRect(g_app.hCtlRxMeter, NULL, FALSE);
                }
            }
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, TIMER_UI_POLL);
            audio_tx_destroy(&g_app.tx);
            audio_rx_destroy(&g_app.rx);
            kb_free(&g_app.kb);
            if (g_app.autolog_fp) { fclose(g_app.autolog_fp); g_app.autolog_fp = NULL; }
            if (g_app.hFontUI) DeleteObject(g_app.hFontUI);
            if (g_app.hFontUIBold) DeleteObject(g_app.hFontUIBold);
            if (g_app.hFontTitle) DeleteObject(g_app.hFontTitle);
            if (g_app.hFontMono) DeleteObject(g_app.hFontMono);
            if (g_app.hBrWindow) DeleteObject(g_app.hBrWindow);
            if (g_app.hBrPanel) DeleteObject(g_app.hBrPanel);
            if (g_app.hBrEdit) DeleteObject(g_app.hBrEdit);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

static void enable_dpi_awareness_xp_safe(void) {
    typedef BOOL (WINAPI *pfnDPI)(void);
    HMODULE hU = GetModuleHandleA("user32.dll");
    if (hU) { pfnDPI fn = (pfnDPI)GetProcAddress(hU, "SetProcessDPIAware"); if (fn) fn(); }
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmdLine, int nCmdShow) {
    WNDCLASSA wc; INITCOMMONCONTROLSEX icc; HDC hdc; int dpi; HWND hwnd; MSG msg;
    (void)hPrev; (void)lpCmdLine;
    enable_dpi_awareness_xp_safe();

    memset(&g_app, 0, sizeof(g_app));
    g_app.hInst = hInst; g_app.dark_mode = 1; g_app.font_size_idx = 1;
    g_app.cb = OTP_CB_CTFOX; g_app.uos_enabled = 1; g_app.squelch_pct = 15;

    hdc = GetDC(NULL); dpi = GetDeviceCaps(hdc, LOGPIXELSY); ReleaseDC(NULL, hdc);
    g_app.dpi_scale = (dpi > 0) ? ((double)dpi / 96.0) : 1.0;

    icc.dwSize = sizeof(icc); icc.dwICC = ICC_STANDARD_CLASSES | ICC_BAR_CLASSES;
    InitCommonControlsEx(&icc);

    memset(&wc, 0, sizeof(wc));
    wc.style = CS_HREDRAW | CS_VREDRAW; wc.hInstance = hInst; wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.lpfnWndProc = meter_wnd_proc; wc.lpszClassName = METER_CLASS_NAME; RegisterClassA(&wc);
    wc.lpfnWndProc = prog_wnd_proc;  wc.lpszClassName = PROG_CLASS_NAME;  RegisterClassA(&wc);
    wc.lpfnWndProc = main_wnd_proc;  wc.hIcon = LoadIconA(NULL, IDI_APPLICATION);
    wc.lpszClassName = APP_CLASS_NAME; RegisterClassA(&wc);

    hwnd = CreateWindowExA(0, APP_CLASS_NAME, APP_TITLE,
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, S(1220), S(800), NULL, NULL, hInst, NULL);
    if (!hwnd) return 1;

    ShowWindow(hwnd, nCmdShow); UpdateWindow(hwnd);
    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessageA(hwnd, &msg)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    }
    return (int)msg.wParam;
}
