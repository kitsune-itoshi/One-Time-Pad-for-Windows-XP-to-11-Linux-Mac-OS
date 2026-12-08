#include <gtk/gtk.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../core/otp_core.h"
#include "../../core/keybook.h"
#include "../../core/rtty_dsp.h"
#include "../../core/wav_io.h"
#include "audio_alsa.h"

static const char *CSS_DARK_FMT =
    "window, notebook, box { background-color: #0a0d12; color: #ffffff; }"
    "notebook header { background-color: #10151d; border-bottom: 2px solid #5c728e; }"
    "notebook tab { background-color: #1e2736; color: #ffffff; padding: 8px 14px; font-weight: bold; border: 1px solid #a8c0dc; }"
    "notebook tab:checked { background-color: #0076d6; color: #ffffff; border: 2px solid #ffdc00; }"
    "button { background-image: none; background-color: #1e2736; color: #ffffff; border: 1px solid #a8c0dc; font-weight: bold; padding: 6px 10px; }"
    "button:hover { background-color: #2e3c52; border-color: #ffffff; }"
    "button.primary { background-color: #0076d6; color: #ffffff; border-color: #ffffff; }"
    "button.success { background-color: #008a48; color: #ffffff; border-color: #ffffff; }"
    "button.danger  { background-color: #c62222; color: #ffffff; border-color: #ffffff; }"
    "button.toggle-on { background-color: #d69e00; color: #000000; border-color: #ffffff; }"
    "textview, textview text, treeview { background-color: #000000; color: #ffffff; font-family: monospace; font-weight: bold; font-size: %dpt; }"
    "textview.col-ct text { color: #ff7676; }"
    "textview.col-pt text { color: #ffb84d; }"
    "textview.col-en text { color: #62ff94; }"
    "textview.col-kt text { color: #6eceff; }"
    "label.hdr-ct { color: #ff7676; font-weight: bold; }"
    "label.hdr-pt { color: #ffb84d; font-weight: bold; }"
    "label.hdr-en { color: #62ff94; font-weight: bold; }"
    "label.hdr-kt { color: #6eceff; font-weight: bold; }"
    "label.status { background-color: #10151d; color: #ffffff; padding: 6px 10px; }";

static const char *CSS_LIGHT_FMT =
    "window, notebook, box { background-color: #ebeff5; color: #000000; }"
    "notebook header { background-color: #e0e6f0; border-bottom: 2px solid #202a38; }"
    "notebook tab { background-color: #f4f6fa; color: #000000; padding: 8px 14px; font-weight: bold; border: 1px solid #18202c; }"
    "notebook tab:checked { background-color: #00449e; color: #ffffff; border: 2px solid #0052cc; }"
    "button { background-image: none; background-color: #f4f6fa; color: #000000; border: 1px solid #18202c; font-weight: bold; padding: 6px 10px; }"
    "button:hover { background-color: #dee8f8; }"
    "button.primary { background-color: #00449e; color: #ffffff; }"
    "button.success { background-color: #006837; color: #ffffff; }"
    "button.danger  { background-color: #b00020; color: #ffffff; }"
    "button.toggle-on { background-color: #00449e; color: #ffffff; }"
    "textview, textview text, treeview { background-color: #ffffff; color: #000000; font-family: monospace; font-weight: bold; font-size: %dpt; }"
    "textview.col-ct text { color: #a80018; }"
    "textview.col-pt text { color: #9c4200; }"
    "textview.col-en text { color: #00622e; }"
    "textview.col-kt text { color: #003e94; }"
    "label.hdr-ct { color: #a80018; font-weight: bold; }"
    "label.hdr-pt { color: #9c4200; font-weight: bold; }"
    "label.hdr-en { color: #00622e; font-weight: bold; }"
    "label.hdr-kt { color: #003e94; font-weight: bold; }"
    "label.status { background-color: #e0e6f0; color: #000000; padding: 6px 10px; }";

typedef struct {
    GtkWidget *win, *notebook, *lbl_status, *btn_theme, *btn_font;
    GtkCssProvider *css;
    int dark_mode, font_idx, auto_burn, uos_enabled, reverse_tones, squelch_pct, suppress_edit;
    otp_checkerboard_t cb;

    keybook_t kb;
    char active_key_id[KB_ID_MAX_LEN];
    char cipher_key_id[KB_ID_MAX_LEN];
    uint8_t pt_digits[OTP_MAX_DIGITS]; size_t pt_len;
    uint8_t kt_digits[OTP_MAX_DIGITS]; size_t kt_len;
    uint8_t ct_digits[OTP_MAX_DIGITS]; size_t ct_len;

    /* Key Book Widgets */
    GtkWidget *cmb_sec, *cmb_grp, *btn_autoburn, *lbl_kb_summary, *tree_kb;
    GtkListStore *store_kb;

    /* OTP Widgets */
    GtkWidget *cmb_cb, *lbl_active_key;
    GtkTextBuffer *buf_ct, *buf_pt_num, *buf_pt_eng, *buf_kt;

    /* RTTY Widgets */
    GtkWidget *ent_out, *ent_in, *btn_uos, *btn_rev, *prog_tx;
    GtkTextBuffer *buf_tx, *buf_rx;
    GtkWidget *txt_rx_view, *btn_autolog, *scl_squelch, *lbl_squelch, *da_meter;

    audio_tx_t tx;
    audio_rx_t rx;
    int autolog_enabled;
    FILE *autolog_fp;
    int rx_last_was_cr;
} app_t;

static app_t g;

static void set_status(const char *msg) {
    size_t av, tx, rx, bn;
    char full[512];
    kb_count_stats(&g.kb, &av, &tx, &rx, &bn);
    snprintf(full, sizeof(full), "%s   |   Book:%s (%u/%u avail)  P:%04u K:%04u C:%04u [%s]",
             msg, g.kb.book_id[0] ? g.kb.book_id : "-", (unsigned)av, (unsigned)g.kb.count,
             (unsigned)((g.pt_len + 1) / 2), (unsigned)((g.kt_len + 1) / 2),
             (unsigned)((g.ct_len + 1) / 2), otp_cb_tag(g.cb));
    gtk_label_set_text(GTK_LABEL(g.lbl_status), full);
}

static void apply_css(void) {
    static const int pts[3] = { 10, 13, 16 };
    char buf[4096];
    snprintf(buf, sizeof(buf), g.dark_mode ? CSS_DARK_FMT : CSS_LIGHT_FMT, pts[g.font_idx]);
    gtk_css_provider_load_from_data(g.css, buf, -1, NULL);
    gtk_button_set_label(GTK_BUTTON(g.btn_theme), g.dark_mode ? "Theme: Dark HC" : "Theme: Light HC");
    gtk_button_set_label(GTK_BUTTON(g.btn_font), g.font_idx == 0 ? "Font: M" : (g.font_idx == 1 ? "Font: L" : "Font: XL"));
}

static char *get_buf_text(GtkTextBuffer *tb) {
    GtkTextIter s, e; gtk_text_buffer_get_bounds(tb, &s, &e);
    return gtk_text_buffer_get_text(tb, &s, &e, FALSE);
}

static void show_msg(GtkMessageType type, const char *title, const char *msg) {
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(g.win), GTK_DIALOG_MODAL, type, GTK_BUTTONS_OK, "%s", msg);
    gtk_window_set_title(GTK_WINDOW(d), title);
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
}

static void kb_refresh_tree(void) {
    size_t i, av, tx, rx, bn;
    char sum[320];
    gtk_list_store_clear(g.store_kb);
    for (i = 0; i < g.kb.count; ++i) {
        const kb_entry_t *e = &g.kb.entries[i];
        GtkTreeIter it;
        char szbuf[32], prev[48];
        snprintf(szbuf, sizeof(szbuf), "%u grp", (unsigned)((e->digit_count + 1) / 2));
        if (e->status == KB_STATUS_BURNED) strcpy(prev, "[ZEROED]");
        else if (e->digit_count >= 8) snprintf(prev, sizeof(prev), "%d%d %d%d %d%d %d%d ...",
            e->digits[0], e->digits[1], e->digits[2], e->digits[3],
            e->digits[4], e->digits[5], e->digits[6], e->digits[7]);
        else strcpy(prev, "...");
        gtk_list_store_append(g.store_kb, &it);
        gtk_list_store_set(g.store_kb, &it, 0, e->id, 1, kb_status_name(e->status),
                           2, szbuf, 3, e->used_at, 4, prev, -1);
    }
    kb_count_stats(&g.kb, &av, &tx, &rx, &bn);
    snprintf(sum, sizeof(sum), "BOOK: %s  |  AVAILABLE: %u  |  USED_TX: %u  |  USED_RX: %u  |  BURNED: %u  |  FILE: %s",
             g.kb.book_id[0] ? g.kb.book_id : "-", (unsigned)av, (unsigned)tx, (unsigned)rx, (unsigned)bn,
             g.kb.file_path[0] ? g.kb.file_path : "UNSAVED");
    gtk_label_set_text(GTK_LABEL(g.lbl_kb_summary), sum);
}

static void otp_refresh(int u_en, int u_pt, int u_kt, int u_ct) {
    char *tmp = (char *)malloc(160000);
    char kbadge[96];
    if (!tmp) return;
    g.suppress_edit = 1;
    if (u_pt) {
        otp_format_groups(g.pt_digits, g.pt_len, g.cb, OTP_ROLE_PT, 0, 1, "\n", tmp, 160000);
        gtk_text_buffer_set_text(g.buf_pt_num, tmp, -1);
    }
    if (u_kt) {
        if (g.active_key_id[0]) {
            snprintf(tmp, 64, ";KEY-ID: %s\n", g.active_key_id);
            otp_format_groups(g.kt_digits, g.kt_len, g.cb, OTP_ROLE_KT, 0, 1, "\n",
                              tmp + strlen(tmp), 160000 - strlen(tmp));
        } else {
            otp_format_groups(g.kt_digits, g.kt_len, g.cb, OTP_ROLE_KT, 0, 1, "\n", tmp, 160000);
        }
        gtk_text_buffer_set_text(g.buf_kt, tmp, -1);
    }
    if (u_ct) {
        if (g.cipher_key_id[0] && g.ct_len > 0) {
            snprintf(tmp, 64, ";KEY-ID: %s\n", g.cipher_key_id);
            otp_format_groups(g.ct_digits, g.ct_len, g.cb, OTP_ROLE_CT, 0, 1, "\n",
                              tmp + strlen(tmp), 160000 - strlen(tmp));
        } else {
            otp_format_groups(g.ct_digits, g.ct_len, g.cb, OTP_ROLE_CT, 0, 1, "\n", tmp, 160000);
        }
        gtk_text_buffer_set_text(g.buf_ct, tmp, -1);
    }
    if (u_en) {
        otp_decode_digits(g.cb, g.pt_digits, g.pt_len, tmp, 160000);
        gtk_text_buffer_set_text(g.buf_pt_eng, tmp, -1);
    }
    g.suppress_edit = 0;
    free(tmp);

    if (g.active_key_id[0]) {
        int idx = kb_find_by_id(&g.kb, g.active_key_id);
        snprintf(kbadge, sizeof(kbadge), "ACTIVE KEY: %s [%s]", g.active_key_id,
                 idx >= 0 ? kb_status_name(g.kb.entries[idx].status) : "EXTERNAL");
    } else {
        strcpy(kbadge, "ACTIVE KEY: CUSTOM / UNTRACKED");
    }
    gtk_label_set_text(GTK_LABEL(g.lbl_active_key), kbadge);
}

static int get_selected_kb_index(void) {
    GtkTreeSelection *sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(g.tree_kb));
    GtkTreeModel *model; GtkTreeIter it;
    if (gtk_tree_selection_get_selected(sel, &model, &it)) {
        GtkTreePath *p = gtk_tree_model_get_path(model, &it);
        int idx = gtk_tree_path_get_indices(p)[0];
        gtk_tree_path_free(p);
        return idx;
    }
    return -1;
}

static int kb_load_into_otp(int idx, int switch_tab) {
    kb_entry_t *e;
    if (idx < 0 || (size_t)idx >= g.kb.count) return 0;
    e = &g.kb.entries[idx];
    if (e->status == KB_STATUS_BURNED) {
        show_msg(GTK_MESSAGE_WARNING, "Key Burned", "This key section is BURNED (zeroed) and cannot be used.");
        return 0;
    }
    memcpy(g.kt_digits, e->digits, e->digit_count);
    g.kt_len = e->digit_count;
    strncpy(g.active_key_id, e->id, KB_ID_MAX_LEN - 1);
    g.active_key_id[KB_ID_MAX_LEN - 1] = '\0';
    otp_refresh(0, 0, 1, 0);
    if (switch_tab) gtk_notebook_set_current_page(GTK_NOTEBOOK(g.notebook), 1);
    set_status("Loaded key section into OTP Workbench.");
    return 1;
}

static void on_kb_gen(GtkButton *b, gpointer u) {
    static const size_t secs_tbl[] = {10, 25, 50, 100, 250, 500};
    static const size_t grps_tbl[] = {64, 128, 256, 512, 1024, 2048};
    int si = gtk_combo_box_get_active(GTK_COMBO_BOX(g.cmb_sec));
    int gi = gtk_combo_box_get_active(GTK_COMBO_BOX(g.cmb_grp));
    (void)b; (void)u;
    if (kb_generate_book(&g.kb, secs_tbl[si >= 0 ? si : 1], grps_tbl[gi >= 0 ? gi : 1])) {
        g.active_key_id[0] = '\0';
        kb_refresh_tree();
        set_status("Generated new Key Book! Save & Export a Partner Copy before encrypting.");
    }
}

static void on_kb_use_next(GtkButton *b, gpointer u) {
    int idx = kb_find_next_available(&g.kb, g.pt_len ? g.pt_len : 2);
    (void)b; (void)u;
    if (idx < 0) idx = kb_find_next_available(&g.kb, 2);
    if (idx < 0) { show_msg(GTK_MESSAGE_WARNING, "No Keys", "No AVAILABLE unused keys remain. Generate a new Key Book."); return; }
    kb_load_into_otp(idx, 1);
}
static void on_kb_use_sel(GtkButton *b, gpointer u) { (void)b; (void)u; kb_load_into_otp(get_selected_kb_index(), 1); }

static void on_kb_save_impl(int partner_clean) {
    GtkWidget *dlg = gtk_file_chooser_dialog_new(
        partner_clean ? "Export Clean Partner Copy (AVAILABLE Keys Only)" : "Save Key Book",
        GTK_WINDOW(g.win), GTK_FILE_CHOOSER_ACTION_SAVE,
        "_Cancel", GTK_RESPONSE_CANCEL, "_Save", GTK_RESPONSE_ACCEPT, NULL);
    gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(dlg), partner_clean ? "KEYBOOK_PARTNER.TXT" : "KEYBOOK.TXT");
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        char *path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dlg));
        char err[256] = {0};
        if (kb_save_file(&g.kb, path, partner_clean, err, sizeof(err))) {
            kb_refresh_tree();
            set_status(partner_clean ? "Exported clean Partner Key Book copy." : "Saved Key Book (auto-save active).");
        } else show_msg(GTK_MESSAGE_ERROR, "Save Error", err);
        g_free(path);
    }
    gtk_widget_destroy(dlg);
}
static void on_kb_save(GtkButton *b, gpointer u)    { (void)b; (void)u; on_kb_save_impl(0); }
static void on_kb_partner(GtkButton *b, gpointer u) { (void)b; (void)u; on_kb_save_impl(1); }

static void on_kb_load(GtkButton *b, gpointer u) {
    GtkWidget *dlg = gtk_file_chooser_dialog_new("Load Key Book", GTK_WINDOW(g.win),
        GTK_FILE_CHOOSER_ACTION_OPEN, "_Cancel", GTK_RESPONSE_CANCEL, "_Open", GTK_RESPONSE_ACCEPT, NULL);
    (void)b; (void)u;
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        char *path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dlg));
        char err[256] = {0};
        if (kb_load_file(&g.kb, path, err, sizeof(err))) { kb_refresh_tree(); set_status("Loaded Key Book."); }
        else show_msg(GTK_MESSAGE_ERROR, "Load Error", err);
        g_free(path);
    }
    gtk_widget_destroy(dlg);
}

static void on_kb_split(GtkButton *b, gpointer u) {
    static const size_t grps_tbl[] = {64, 128, 256, 512, 1024, 2048};
    int gi = gtk_combo_box_get_active(GTK_COMBO_BOX(g.cmb_grp));
    GtkWidget *dlg = gtk_file_chooser_dialog_new("Split Raw Key File into Sections", GTK_WINDOW(g.win),
        GTK_FILE_CHOOSER_ACTION_OPEN, "_Cancel", GTK_RESPONSE_CANCEL, "_Open", GTK_RESPONSE_ACCEPT, NULL);
    (void)b; (void)u;
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        char *path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dlg));
        gchar *raw = NULL; gsize rlen = 0;
        if (g_file_get_contents(path, &raw, &rlen, NULL)) {
            uint8_t *d = (uint8_t *)malloc(rlen + 16);
            size_t dl = d ? otp_parse_digits(raw, rlen, d, rlen + 16, NULL, NULL) : 0;
            if (dl > 0 && kb_create_from_raw_digits(&g.kb, d, dl, grps_tbl[gi >= 0 ? gi : 1]) > 0) {
                kb_refresh_tree(); set_status("Sliced raw key file into uniquely ID'd sections.");
            }
            free(d); g_free(raw);
        }
        g_free(path);
    }
    gtk_widget_destroy(dlg);
}

static void on_kb_burn(GtkButton *b, gpointer u) {
    int idx = get_selected_kb_index(); (void)b; (void)u;
    if (kb_burn_entry(&g.kb, idx)) { kb_refresh_tree(); set_status("Burned (zeroed) selected key."); }
}
static void on_kb_autoburn(GtkButton *b, gpointer u) {
    (void)u; g.auto_burn = !g.auto_burn;
    gtk_button_set_label(b, g.auto_burn ? "Auto-Burn: ON" : "Auto-Burn: OFF");
}
static void on_kb_send_rtty(GtkButton *b, gpointer u) {
    int idx = get_selected_kb_index(); char *out; (void)b; (void)u;
    if (idx < 0 || (size_t)idx >= g.kb.count || g.kb.entries[idx].status == KB_STATUS_BURNED) return;
    out = (char *)malloc(160000);
    if (!out) return;
    kb_format_with_key_id(g.kb.entries[idx].digits, g.kb.entries[idx].digit_count, g.cb, OTP_ROLE_KT,
                          g.kb.entries[idx].id, 1, 0, "\n", out, 160000);
    gtk_text_buffer_set_text(g.buf_tx, out, -1);
    free(out);
    gtk_notebook_set_current_page(GTK_NOTEBOOK(g.notebook), 2);
    set_status("Sent selected Key (with ;KEY-ID header) to RTTY TX.");
}

/* ---- OTP Handlers ---- */
static void on_eng_changed(GtkTextBuffer *tb, gpointer u) {
    char *t; (void)u; if (g.suppress_edit) return;
    t = get_buf_text(tb); g.pt_len = otp_encode_text(g.cb, t, strlen(t), g.pt_digits, OTP_MAX_DIGITS); g_free(t);
    otp_refresh(0, 1, 0, 0);
}
static void on_kt_changed(GtkTextBuffer *tb, gpointer u) {
    char *t, id[KB_ID_MAX_LEN] = {0}; (void)u; if (g.suppress_edit) return;
    t = get_buf_text(tb);
    g.kt_len = otp_parse_digits(t, strlen(t), g.kt_digits, OTP_MAX_DIGITS, NULL, NULL);
    if (kb_extract_key_id(t, strlen(t), id, sizeof(id))) strncpy(g.active_key_id, id, KB_ID_MAX_LEN - 1);
    else g.active_key_id[0] = '\0';
    g_free(t);
}
static void on_ct_changed(GtkTextBuffer *tb, gpointer u) {
    char *t, id[KB_ID_MAX_LEN] = {0}; (void)u; if (g.suppress_edit) return;
    t = get_buf_text(tb);
    g.ct_len = otp_parse_digits(t, strlen(t), g.ct_digits, OTP_MAX_DIGITS, NULL, NULL);
    if (kb_extract_key_id(t, strlen(t), id, sizeof(id))) strncpy(g.cipher_key_id, id, KB_ID_MAX_LEN - 1);
    else g.cipher_key_id[0] = '\0';
    g_free(t);
}
static void on_cb_changed(GtkComboBox *c, gpointer u) {
    int i = gtk_combo_box_get_active(c); (void)u;
    if (i >= 0 && i < OTP_CB_COUNT) { g.cb = (otp_checkerboard_t)i; on_eng_changed(g.buf_pt_eng, NULL); }
}

static void on_otp_encrypt(GtkButton *b, gpointer u) {
    int kb_idx = -1; (void)b; (void)u;
    on_eng_changed(g.buf_pt_eng, NULL); on_kt_changed(g.buf_kt, NULL);
    if (g.pt_len == 0) { show_msg(GTK_MESSAGE_INFO, "Encrypt", "Type Plain English first."); return; }
    if (g.active_key_id[0]) {
        kb_idx = kb_find_by_id(&g.kb, g.active_key_id);
        if (kb_idx >= 0 && !kb_can_encrypt(g.kb.entries[kb_idx].status)) {
            show_msg(GTK_MESSAGE_ERROR, "KEY REUSE BLOCKED",
                     "This Key ID has already been USED or BURNED! Click 'Next Unused Key' to load an AVAILABLE key.");
            return;
        }
    }
    if (g.kt_len < g.pt_len) { show_msg(GTK_MESSAGE_WARNING, "Key Too Short", "Keytext is shorter than Plaintext."); return; }
    if (otp_encrypt_mod10(g.pt_digits, g.pt_len, g.kt_digits, g.kt_len, g.ct_digits, OTP_MAX_DIGITS)) {
        g.ct_len = g.pt_len;
        strncpy(g.cipher_key_id, g.active_key_id, KB_ID_MAX_LEN - 1);
        if (kb_idx >= 0) {
            kb_mark_used_tx(&g.kb, kb_idx, g.auto_burn);
            if (g.auto_burn) { memset(g.kt_digits, 0, sizeof(g.kt_digits)); g.kt_len = 0; }
            kb_refresh_tree();
        }
        otp_refresh(0, 1, 1, 1);
        set_status("Encrypted & marked key USED_TX (locked from reuse!).");
    }
}

static void on_otp_decrypt(GtkButton *b, gpointer u) {
    int kb_idx = -1; (void)b; (void)u;
    on_ct_changed(g.buf_ct, NULL); on_kt_changed(g.buf_kt, NULL);
    if (g.ct_len == 0) return;
    if (g.cipher_key_id[0] && strcmp(g.cipher_key_id, g.active_key_id) != 0) {
        int f = kb_find_by_id(&g.kb, g.cipher_key_id);
        if (f >= 0) kb_load_into_otp(f, 0);
    }
    if (g.kt_len < g.ct_len) { show_msg(GTK_MESSAGE_WARNING, "Key Too Short", "Load matching Key ID from Key Book first."); return; }
    if (otp_decrypt_mod10(g.ct_digits, g.ct_len, g.kt_digits, g.kt_len, g.pt_digits, OTP_MAX_DIGITS)) {
        g.pt_len = g.ct_len;
        if (g.active_key_id[0]) {
            kb_idx = kb_find_by_id(&g.kb, g.active_key_id);
            if (kb_idx >= 0 && g.kb.entries[kb_idx].status == KB_STATUS_AVAILABLE) {
                kb_mark_used_rx(&g.kb, kb_idx, g.auto_burn);
                kb_refresh_tree();
            }
        }
        otp_refresh(1, 1, 1, 1);
        set_status("Decrypted Ciphertext -> Plain English!");
    }
}

static void on_send_ct(GtkButton *b, gpointer u) {
    char *out; (void)b; (void)u;
    if (g.ct_len == 0) return;
    out = (char *)malloc(160000);
    kb_format_with_key_id(g.ct_digits, g.ct_len, g.cb, OTP_ROLE_CT, g.cipher_key_id, 1, 0, "\n", out, 160000);
    gtk_text_buffer_set_text(g.buf_tx, out, -1); free(out);
    gtk_notebook_set_current_page(GTK_NOTEBOOK(g.notebook), 2);
    set_status("Loaded Ciphertext (with visible ;KEY-ID) into RTTY TX.");
}

static void append_rx(const char *s, size_t n) {
    char clean[4096]; size_t ci = 0, i; GtkTextIter end;
    for (i = 0; i < n && ci + 1 < sizeof(clean); ++i) {
        if (s[i] == '\r') { clean[ci++] = '\n'; g.rx_last_was_cr = 1; }
        else if (s[i] == '\n') { if (!g.rx_last_was_cr) clean[ci++] = '\n'; g.rx_last_was_cr = 0; }
        else { clean[ci++] = s[i]; g.rx_last_was_cr = 0; }
    }
    clean[ci] = '\0'; if (ci == 0) return;
    gtk_text_buffer_get_end_iter(g.buf_rx, &end);
    gtk_text_buffer_insert(g.buf_rx, &end, clean, (gint)ci);
    gtk_text_view_scroll_to_iter(GTK_TEXT_VIEW(g.txt_rx_view), &end, 0.0, FALSE, 0.0, 1.0);
    if (g.autolog_enabled && g.autolog_fp) { fwrite(clean, 1, ci, g.autolog_fp); fflush(g.autolog_fp); }
}

static void on_tx_start(GtkButton *b, gpointer u) {
    char *txt = get_buf_text(g.buf_tx); char err[256] = {0}; (void)b; (void)u;
    if (!audio_tx_start(&g.tx, gtk_entry_get_text(GTK_ENTRY(g.ent_out)), g.reverse_tones, txt, strlen(txt), err, sizeof(err)))
        show_msg(GTK_MESSAGE_ERROR, "TX Error", err);
    else set_status("Transmitting 45.45 baud RTTY...");
    g_free(txt);
}
static void on_tx_stop(GtkButton *b, gpointer u) { (void)b; (void)u; audio_tx_stop(&g.tx); }
static void on_tx_wav(GtkButton *b, gpointer u) {
    char *txt = get_buf_text(g.buf_tx); GtkWidget *dlg; (void)b; (void)u;
    dlg = gtk_file_chooser_dialog_new("Export RTTY WAV", GTK_WINDOW(g.win), GTK_FILE_CHOOSER_ACTION_SAVE,
                                      "_Cancel", GTK_RESPONSE_CANCEL, "_Save", GTK_RESPONSE_ACCEPT, NULL);
    gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(dlg), "rtty_output.wav");
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        char *p = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dlg)), err[256] = {0};
        wav_export_rtty(p, txt, strlen(txt), RTTY_DEFAULT_SR, g.reverse_tones, err, sizeof(err));
        g_free(p); set_status("Exported RTTY WAV.");
    }
    gtk_widget_destroy(dlg); g_free(txt);
}

typedef struct { char *buf; size_t len, cap; } dacc_t;
static void wcb(char c, void *u) {
    dacc_t *a = (dacc_t *)u;
    if (a->len + 1 >= a->cap) { a->cap = a->cap ? a->cap * 2 : 4096; a->buf = (char *)realloc(a->buf, a->cap); }
    if (a->buf) a->buf[a->len++] = c;
}
static void on_rx_wav(GtkButton *b, gpointer u) {
    GtkWidget *dlg = gtk_file_chooser_dialog_new("Decode RTTY WAV", GTK_WINDOW(g.win), GTK_FILE_CHOOSER_ACTION_OPEN,
                                                 "_Cancel", GTK_RESPONSE_CANCEL, "_Open", GTK_RESPONSE_ACCEPT, NULL);
    (void)b; (void)u;
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        char *p = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dlg)), err[256] = {0};
        int16_t *pcm = NULL; size_t n = 0; int sr = 0;
        if (wav_load_pcm16_mono(p, &pcm, &n, &sr, err, sizeof(err))) {
            rtty_demod_t d; dacc_t acc = {0};
            rtty_demod_init(&d, sr, g.reverse_tones, g.uos_enabled, (double)g.squelch_pct/100.0, wcb, &acc);
            rtty_demod_process(&d, pcm, n); free(pcm);
            if (acc.len > 0) append_rx(acc.buf, acc.len);
            free(acc.buf); set_status("Decoded WAV.");
        }
        g_free(p);
    }
    gtk_widget_destroy(dlg);
}
static void on_rx_start(GtkButton *b, gpointer u) {
    char err[256] = {0}; (void)b; (void)u;
    if (!audio_rx_start(&g.rx, gtk_entry_get_text(GTK_ENTRY(g.ent_in)), g.reverse_tones, g.uos_enabled,
                        (double)g.squelch_pct/100.0, err, sizeof(err))) show_msg(GTK_MESSAGE_ERROR, "RX Error", err);
    else set_status("Listening for 45.45 baud RTTY...");
}
static void on_rx_stop(GtkButton *b, gpointer u) { (void)b; (void)u; audio_rx_stop(&g.rx); }

static void on_rx_to_ct(GtkButton *b, gpointer u) {
    char *txt = get_buf_text(g.buf_rx), id[KB_ID_MAX_LEN] = {0};
    otp_checkerboard_t dcb = g.cb; otp_role_t dr = OTP_ROLE_UNKNOWN; (void)b; (void)u;
    kb_extract_key_id(txt, strlen(txt), id, sizeof(id));
    g.ct_len = otp_parse_digits(txt, strlen(txt), g.ct_digits, OTP_MAX_DIGITS, &dcb, &dr);
    g.cb = dcb; gtk_combo_box_set_active(GTK_COMBO_BOX(g.cmb_cb), (int)g.cb);
    strncpy(g.cipher_key_id, id, KB_ID_MAX_LEN - 1);
    g_free(txt);
    otp_refresh(0, 0, 0, 1);
    if (id[0]) {
        int idx = kb_find_by_id(&g.kb, id);
        if (idx >= 0) kb_load_into_otp(idx, 1);
        else gtk_notebook_set_current_page(GTK_NOTEBOOK(g.notebook), 1);
    } else gtk_notebook_set_current_page(GTK_NOTEBOOK(g.notebook), 1);
    set_status("Imported RX Ciphertext & checked Key Book for matching Key ID.");
}

static void on_rx_to_kt(GtkButton *b, gpointer u) {
    char *txt = get_buf_text(g.buf_rx), id[KB_ID_MAX_LEN] = {0};
    uint8_t d[OTP_MAX_DIGITS]; size_t dl; (void)b; (void)u;
    kb_extract_key_id(txt, strlen(txt), id, sizeof(id));
    dl = otp_parse_digits(txt, strlen(txt), d, OTP_MAX_DIGITS, NULL, NULL);
    g_free(txt);
    if (dl > 0) {
        int idx = kb_add_entry(&g.kb, id[0] ? id : NULL, d, dl, KB_STATUS_AVAILABLE, "-");
        if (idx >= 0) { kb_autosave(&g.kb); kb_refresh_tree(); kb_load_into_otp(idx, 1); }
    }
}

static gboolean on_draw_meter(GtkWidget *w, cairo_t *cr, gpointer u) {
    int wd = gtk_widget_get_allocated_width(w), ht = gtk_widget_get_allocated_height(w);
    rx_telemetry_t t; int on = audio_rx_is_running(&g.rx); double mv, sv; (void)u;
    if (on) audio_rx_get_telemetry(&g.rx, &t); else memset(&t, 0, sizeof(t));
    cairo_set_source_rgb(cr, g.dark_mode ? 0 : 1, g.dark_mode ? 0 : 1, g.dark_mode ? 0 : 1);
    cairo_rectangle(cr, 0, 0, wd, ht); cairo_fill(cr);
    mv = t.mark_env * 1.4; if (mv > 1.0) mv = 1.0;
    sv = t.space_env * 1.4; if (sv > 1.0) sv = 1.0;
    cairo_set_source_rgb(cr, 0, 0.85, 1); cairo_rectangle(cr, 80, 6, (wd - 220) * mv, ht/2 - 8); cairo_fill(cr);
    cairo_set_source_rgb(cr, 1, 0.82, 0); cairo_rectangle(cr, 80, ht/2 + 2, (wd - 220) * sv, ht/2 - 8); cairo_fill(cr);
    return FALSE;
}

static gboolean on_poll(gpointer u) {
    char c[512]; size_t n; (void)u;
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(g.prog_tx), audio_tx_is_running(&g.tx) ? audio_tx_progress(&g.tx) : 0.0);
    if (audio_rx_is_running(&g.rx)) {
        n = audio_rx_pop_chars(&g.rx, c, sizeof(c));
        if (n > 0) append_rx(c, n);
        gtk_widget_queue_draw(g.da_meter);
    }
    return TRUE;
}

static void on_theme(GtkButton *b, gpointer u) { (void)b; (void)u; g.dark_mode = !g.dark_mode; apply_css(); }
static void on_font(GtkButton *b, gpointer u)  { (void)b; (void)u; g.font_idx = (g.font_idx + 1) % 3; apply_css(); }
static void on_ref(GtkButton *b, gpointer u)   { (void)b; (void)u; show_msg(GTK_MESSAGE_INFO, otp_cb_name(g.cb), otp_cb_reference_text(g.cb)); }

static GtkWidget *mk_btn(const char *l, const char *c, GCallback cb) {
    GtkWidget *b = gtk_button_new_with_label(l);
    if (c) gtk_style_context_add_class(gtk_widget_get_style_context(b), c);
    if (cb) g_signal_connect(b, "clicked", cb, NULL);
    return b;
}
static GtkWidget *mk_pane(const char *h, const char *hc, const char *tc, int ed, GtkTextBuffer **ob, GtkWidget **ov) {
    GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4), *l = gtk_label_new(h);
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL), *tv = gtk_text_view_new();
    gtk_widget_set_halign(l, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(l), hc);
    gtk_style_context_add_class(gtk_widget_get_style_context(tv), tc);
    gtk_text_view_set_editable(GTK_TEXT_VIEW(tv), ed);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(tv), GTK_WRAP_CHAR);
    gtk_container_add(GTK_CONTAINER(sw), tv);
    gtk_box_pack_start(GTK_BOX(vb), l, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vb), sw, TRUE, TRUE, 0);
    if (ob) *ob = gtk_text_view_get_buffer(GTK_TEXT_VIEW(tv));
    if (ov) *ov = tv;
    return vb;
}

int main(int argc, char **argv) {
    GtkWidget *root, *hdr, *kb_box, *kb_r1, *kb_r2, *sw_kb;
    GtkWidget *otp_box, *otp_r1, *cols, *mid;
    GtkWidget *rtty_box, *dev_r, *tx_r, *rx_r;
    const char *sec_o[] = {"10","25","50","100","250","500"};
    const char *grp_o[] = {"64","128","256","512","1024","2048"};
    const char *col_t[] = {"Key ID", "Status", "Size", "Used At", "Preview"};
    int i;

    gtk_init(&argc, &argv);
    memset(&g, 0, sizeof(g));
    g.dark_mode = 1; g.font_idx = 1; g.cb = OTP_CB_CTFOX; g.uos_enabled = 1; g.squelch_pct = 15;
    kb_init(&g.kb); audio_tx_init(&g.tx); audio_rx_init(&g.rx);

    g.css = gtk_css_provider_new();
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),
        GTK_STYLE_PROVIDER(g.css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

    g.win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(g.win), "OTP + RTTY + Key Tracker (Debian/Ubuntu)");
    gtk_window_set_default_size(GTK_WINDOW(g.win), 1200, 780);
    g_signal_connect(g.win, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(root), 8);
    gtk_container_add(GTK_CONTAINER(g.win), root);

    hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(hdr), gtk_label_new("OTP + RTTY + KEY TRACKER"), FALSE, FALSE, 4);
    g.btn_theme = mk_btn("Theme: Dark HC", NULL, G_CALLBACK(on_theme));
    g.btn_font  = mk_btn("Font: L", NULL, G_CALLBACK(on_font));
    gtk_box_pack_end(GTK_BOX(hdr), g.btn_font, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(hdr), g.btn_theme, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(hdr), mk_btn("Table Ref", NULL, G_CALLBACK(on_ref)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), hdr, FALSE, FALSE, 0);

    g.notebook = gtk_notebook_new();
    gtk_box_pack_start(GTK_BOX(root), g.notebook, TRUE, TRUE, 0);

    /* Tab 1: Key Book */
    kb_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(kb_box), 8);
    kb_r1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    g.cmb_sec = gtk_combo_box_text_new(); for (i=0;i<6;++i) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(g.cmb_sec), sec_o[i]); gtk_combo_box_set_active(GTK_COMBO_BOX(g.cmb_sec), 1);
    g.cmb_grp = gtk_combo_box_text_new(); for (i=0;i<6;++i) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(g.cmb_grp), grp_o[i]); gtk_combo_box_set_active(GTK_COMBO_BOX(g.cmb_grp), 1);
    gtk_box_pack_start(GTK_BOX(kb_r1), gtk_label_new("Sections:"), FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(kb_r1), g.cmb_sec, FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(kb_r1), gtk_label_new("Groups/Key:"), FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(kb_r1), g.cmb_grp, FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(kb_r1), mk_btn("Generate Key Book", "primary", G_CALLBACK(on_kb_gen)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(kb_r1), mk_btn("Split Raw Key...", NULL, G_CALLBACK(on_kb_split)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(kb_r1), mk_btn("Load Book...", NULL, G_CALLBACK(on_kb_load)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(kb_r1), mk_btn("Save Book...", NULL, G_CALLBACK(on_kb_save)), FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(kb_r1), mk_btn("Export Partner Copy...", NULL, G_CALLBACK(on_kb_partner)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(kb_box), kb_r1, FALSE, FALSE, 0);

    kb_r2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    g.btn_autoburn = mk_btn("Auto-Burn: OFF", NULL, G_CALLBACK(on_kb_autoburn));
    gtk_box_pack_start(GTK_BOX(kb_r2), mk_btn("Use Next AVAILABLE -> OTP", "success", G_CALLBACK(on_kb_use_next)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(kb_r2), mk_btn("Load Selected -> OTP", NULL, G_CALLBACK(on_kb_use_sel)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(kb_r2), mk_btn("Send Selected -> RTTY", NULL, G_CALLBACK(on_kb_send_rtty)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(kb_r2), g.btn_autoburn, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(kb_r2), mk_btn("Burn (Zero Key)", "danger", G_CALLBACK(on_kb_burn)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(kb_box), kb_r2, FALSE, FALSE, 0);

    g.lbl_kb_summary = gtk_label_new(""); gtk_widget_set_halign(g.lbl_kb_summary, GTK_ALIGN_START);
    gtk_box_pack_start(GTK_BOX(kb_box), g.lbl_kb_summary, FALSE, FALSE, 2);

    g.store_kb = gtk_list_store_new(5, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING);
    g.tree_kb = gtk_tree_view_new_with_model(GTK_TREE_MODEL(g.store_kb));
    for (i = 0; i < 5; ++i) {
        GtkCellRenderer *r = gtk_cell_renderer_text_new();
        GtkTreeViewColumn *c = gtk_tree_view_column_new_with_attributes(col_t[i], r, "text", i, NULL);
        gtk_tree_view_append_column(GTK_TREE_VIEW(g.tree_kb), c);
    }
    sw_kb = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(sw_kb), g.tree_kb);
    gtk_box_pack_start(GTK_BOX(kb_box), sw_kb, TRUE, TRUE, 0);
    gtk_notebook_append_page(GTK_NOTEBOOK(g.notebook), kb_box, gtk_label_new("1. KEY BOOK & TRACKER"));

    /* Tab 2: OTP */
    otp_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(otp_box), 8);
    otp_r1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    g.cmb_cb = gtk_combo_box_text_new();
    for (i = 0; i < OTP_CB_COUNT; ++i) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(g.cmb_cb), otp_cb_name((otp_checkerboard_t)i));
    gtk_combo_box_set_active(GTK_COMBO_BOX(g.cmb_cb), 0);
    g_signal_connect(g.cmb_cb, "changed", G_CALLBACK(on_cb_changed), NULL);
    g.lbl_active_key = gtk_label_new("ACTIVE KEY: -");
    gtk_box_pack_start(GTK_BOX(otp_r1), g.cmb_cb, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(otp_r1), mk_btn("Next Unused Key", "toggle-on", G_CALLBACK(on_kb_use_next)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(otp_r1), mk_btn("ENCRYPT (P+K)", "primary", G_CALLBACK(on_otp_encrypt)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(otp_r1), mk_btn("DECRYPT (C-K)", "success", G_CALLBACK(on_otp_decrypt)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(otp_r1), mk_btn("Send Cipher -> RTTY", NULL, G_CALLBACK(on_send_ct)), FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(otp_r1), g.lbl_active_key, FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(otp_box), otp_r1, FALSE, FALSE, 0);

    cols = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8); gtk_box_set_homogeneous(GTK_BOX(cols), TRUE);
    gtk_box_pack_start(GTK_BOX(cols), mk_pane("CIPHERTEXT (NUM + ;KEY-ID)", "hdr-ct", "col-ct", 1, &g.buf_ct, NULL), TRUE, TRUE, 0);
    mid = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8); gtk_box_set_homogeneous(GTK_BOX(mid), TRUE);
    gtk_box_pack_start(GTK_BOX(mid), mk_pane("PLAINTEXT (NUM)", "hdr-pt", "col-pt", 0, &g.buf_pt_num, NULL), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(mid), mk_pane("PLAIN ENGLISH - TYPE HERE", "hdr-en", "col-en", 1, &g.buf_pt_eng, NULL), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(cols), mid, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(cols), mk_pane("KEYTEXT (NUM)", "hdr-kt", "col-kt", 1, &g.buf_kt, NULL), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(otp_box), cols, TRUE, TRUE, 0);
    g_signal_connect(g.buf_pt_eng, "changed", G_CALLBACK(on_eng_changed), NULL);
    g_signal_connect(g.buf_kt, "changed", G_CALLBACK(on_kt_changed), NULL);
    g_signal_connect(g.buf_ct, "changed", G_CALLBACK(on_ct_changed), NULL);
    gtk_notebook_append_page(GTK_NOTEBOOK(g.notebook), otp_box, gtk_label_new("2. OTP WORKBENCH (C64 Style)"));

    /* Tab 3: RTTY */
    rtty_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(rtty_box), 8);
    dev_r = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    g.ent_out = gtk_entry_new(); gtk_entry_set_text(GTK_ENTRY(g.ent_out), "default");
    g.ent_in  = gtk_entry_new(); gtk_entry_set_text(GTK_ENTRY(g.ent_in),  "default");
    gtk_box_pack_start(GTK_BOX(dev_r), gtk_label_new("ALSA Out:"), FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(dev_r), g.ent_out, TRUE, TRUE, 2);
    gtk_box_pack_start(GTK_BOX(dev_r), gtk_label_new("ALSA In:"), FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(dev_r), g.ent_in, TRUE, TRUE, 2);
    gtk_box_pack_start(GTK_BOX(rtty_box), dev_r, FALSE, FALSE, 0);

    tx_r = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    g.prog_tx = gtk_progress_bar_new();
    gtk_box_pack_start(GTK_BOX(tx_r), mk_btn("Transmit Audio", "primary", G_CALLBACK(on_tx_start)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(tx_r), mk_btn("Stop TX", "danger", G_CALLBACK(on_tx_stop)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(tx_r), mk_btn("Save .WAV...", NULL, G_CALLBACK(on_tx_wav)), FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(tx_r), g.prog_tx, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rtty_box), tx_r, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rtty_box), mk_pane("TRANSMIT (TX)", "hdr-kt", "col-tx", 1, &g.buf_tx, NULL), TRUE, TRUE, 0);

    rx_r = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_pack_start(GTK_BOX(rx_r), mk_btn("Start Live RX", "success", G_CALLBACK(on_rx_start)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rx_r), mk_btn("Stop RX", "danger", G_CALLBACK(on_rx_stop)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rx_r), mk_btn("Decode .WAV...", NULL, G_CALLBACK(on_rx_wav)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rx_r), mk_btn("Import RX -> Cipher (Auto-Match)", "primary", G_CALLBACK(on_rx_to_ct)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rx_r), mk_btn("Import RX -> Key Book", NULL, G_CALLBACK(on_rx_to_kt)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rtty_box), rx_r, FALSE, FALSE, 0);

    g.da_meter = gtk_drawing_area_new(); gtk_widget_set_size_request(g.da_meter, 400, 38);
    g_signal_connect(g.da_meter, "draw", G_CALLBACK(on_draw_meter), NULL);
    gtk_box_pack_start(GTK_BOX(rtty_box), g.da_meter, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rtty_box), mk_pane("RECEIVE (RX)", "hdr-en", "col-rx", 0, &g.buf_rx, &g.txt_rx_view), TRUE, TRUE, 0);
    gtk_notebook_append_page(GTK_NOTEBOOK(g.notebook), rtty_box, gtk_label_new("3. RTTY MODEM (45.45 Baud)"));

    g.lbl_status = gtk_label_new("Ready."); gtk_widget_set_halign(g.lbl_status, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(g.lbl_status), "status");
    gtk_box_pack_start(GTK_BOX(root), g.lbl_status, FALSE, FALSE, 0);

    apply_css();
    kb_generate_book(&g.kb, 25, 128);
    kb_refresh_tree();
    kb_load_into_otp(0, 0);
    g_timeout_add(40, on_poll, NULL);

    gtk_widget_show_all(g.win);
    gtk_main();

    audio_tx_destroy(&g.tx); audio_rx_destroy(&g.rx); kb_free(&g.kb);
    if (g.autolog_fp) fclose(g.autolog_fp);
    return 0;
}
