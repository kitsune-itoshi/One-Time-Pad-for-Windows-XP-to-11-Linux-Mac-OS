#import <Cocoa/Cocoa.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../core/otp_core.h"
#include "../../core/keybook.h"
#include "../../core/rtty_dsp.h"
#include "../../core/wav_io.h"
#include "audio_coreaudio.h"

@interface RTTYMeterView : NSView
@property (nonatomic) double markEnv, spaceEnv;
@property (nonatomic) BOOL rxRunning, carrierLock, darkMode;
@end

@implementation RTTYMeterView
- (void)drawRect:(NSRect)dirtyRect {
    (void)dirtyRect;
    NSRect b = self.bounds;
    [(self.darkMode ? [NSColor blackColor] : [NSColor whiteColor]) setFill];
    NSRectFill(b);
    double mv = self.markEnv * 1.4; if (mv > 1.0) mv = 1.0;
    double sv = self.spaceEnv * 1.4; if (sv > 1.0) sv = 1.0;
    CGFloat barW = b.size.width - 240.0; if (barW < 60) barW = 60;
    [[NSColor colorWithRed:0.0 green:0.88 blue:1.0 alpha:1.0] setFill];
    NSRectFill(NSMakeRect(90, b.size.height / 2 + 4, barW * mv, b.size.height / 2 - 8));
    [[NSColor colorWithRed:1.0 green:0.82 blue:0.0 alpha:1.0] setFill];
    NSRectFill(NSMakeRect(90, 4, barW * sv, b.size.height / 2 - 8));
    NSDictionary *a = @{ NSFontAttributeName: [NSFont boldSystemFontOfSize:12],
                         NSForegroundColorAttributeName: self.darkMode ? [NSColor whiteColor] : [NSColor blackColor] };
    [@"MARK 2125" drawAtPoint:NSMakePoint(8, b.size.height / 2 + 4) withAttributes:a];
    [@"SPACE 2295" drawAtPoint:NSMakePoint(8, 4) withAttributes:a];
    NSString *st = !self.rxRunning ? @"RX OFF" : (self.carrierLock ? @"CARRIER LOCK" : @"LISTENING");
    [st drawAtPoint:NSMakePoint(b.size.width - 130, b.size.height / 2 - 6) withAttributes:a];
    [[NSColor grayColor] setStroke]; NSFrameRect(b);
}
@end

typedef struct { char *buf; size_t len, cap; } mac_acc_t;
static void mac_wav_cb(char ch, void *ud) {
    mac_acc_t *a = (mac_acc_t *)ud;
    if (a->len + 1 >= a->cap) { a->cap = a->cap ? a->cap * 2 : 4096; a->buf = (char *)realloc(a->buf, a->cap); }
    if (a->buf) a->buf[a->len++] = ch;
}

@interface AppDelegate : NSObject <NSApplicationDelegate, NSTextViewDelegate, NSTableViewDataSource, NSTableViewDelegate> {
    NSWindow *_window;
    NSTabView *_tabs;
    NSTextField *_statusLabel, *_kbSummaryLabel, *_activeKeyLabel;
    NSPopUpButton *_cbPopup, *_secPopup, *_grpPopup;
    NSTableView *_kbTable;

    NSTextView *_tvCt, *_tvPtNum, *_tvPtEng, *_tvKt, *_tvTx, *_tvRx;
    RTTYMeterView *_meterView;
    NSProgressIndicator *_txProg;
    NSButton *_btnTheme, *_btnAutoBurn;

    BOOL _darkMode, _autoBurn, _uosEnabled, _reverseTones, _suppressEdit, _rxLastCr;
    int _fontIdx, _squelchPct;
    otp_checkerboard_t _cb;

    keybook_t _kb;
    char _activeKeyId[KB_ID_MAX_LEN];
    char _cipherKeyId[KB_ID_MAX_LEN];
    uint8_t _ptDigits[OTP_MAX_DIGITS]; size_t _ptLen;
    uint8_t _ktDigits[OTP_MAX_DIGITS]; size_t _ktLen;
    uint8_t _ctDigits[OTP_MAX_DIGITS]; size_t _ctLen;

    audio_tx_t _tx; audio_rx_t _rx;
    NSTimer *_pollTimer;
}
@end

@implementation AppDelegate

- (NSButton *)mkBtn:(NSString *)t frame:(NSRect)r action:(SEL)s {
    NSButton *b = [[NSButton alloc] initWithFrame:r];
    b.title = t; b.bezelStyle = NSBezelStyleRounded; b.target = self; b.action = s;
    return b;
}

- (NSScrollView *)mkTv:(NSRect)r ed:(BOOL)ed out:(NSTextView **)outTv {
    NSScrollView *sv = [[NSScrollView alloc] initWithFrame:r];
    sv.hasVerticalScroller = YES; sv.borderType = NSBezelBorder;
    NSTextView *tv = [[NSTextView alloc] initWithFrame:NSMakeRect(0, 0, r.size.width, r.size.height)];
    tv.editable = ed; tv.richText = NO; tv.automaticQuoteSubstitutionEnabled = NO;
    tv.automaticDashSubstitutionEnabled = NO; tv.delegate = self;
    sv.documentView = tv; if (outTv) *outTv = tv; return sv;
}

- (void)setStatus:(NSString *)msg {
    size_t av, tx, rx, bn;
    kb_count_stats(&_kb, &av, &tx, &rx, &bn);
    _statusLabel.stringValue = [NSString stringWithFormat:@"%@   |   Book:%s (%u/%u avail)  P:%04u K:%04u C:%04u",
        msg, _kb.book_id[0] ? _kb.book_id : "-", (unsigned)av, (unsigned)_kb.count,
        (unsigned)((_ptLen+1)/2), (unsigned)((_ktLen+1)/2), (unsigned)((_ctLen+1)/2)];
}

- (void)refreshKeyBook {
    size_t av, tx, rx, bn;
    kb_count_stats(&_kb, &av, &tx, &rx, &bn);
    _kbSummaryLabel.stringValue = [NSString stringWithFormat:
        @"BOOK: %s  |  AVAILABLE: %u  |  USED_TX: %u  |  USED_RX: %u  |  BURNED: %u",
        _kb.book_id[0] ? _kb.book_id : "-", (unsigned)av, (unsigned)tx, (unsigned)rx, (unsigned)bn];
    [_kbTable reloadData];
}

- (void)applyTheme {
    static const CGFloat pts[3] = {12.0, 14.0, 17.0};
    NSFont *mono = [NSFont monospacedSystemFontOfSize:pts[_fontIdx] weight:NSFontWeightBold];
    NSColor *bg = _darkMode ? [NSColor blackColor] : [NSColor whiteColor];
    _window.appearance = [NSAppearance appearanceNamed:_darkMode ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua];
    for (NSTextView *tv in @[_tvCt, _tvPtNum, _tvPtEng, _tvKt, _tvTx, _tvRx]) {
        tv.font = mono; tv.backgroundColor = bg;
    }
    _tvCt.textColor    = _darkMode ? [NSColor colorWithRed:1.0 green:0.46 blue:0.46 alpha:1] : [NSColor colorWithRed:0.66 green:0 blue:0.09 alpha:1];
    _tvPtNum.textColor = _darkMode ? [NSColor colorWithRed:1.0 green:0.72 blue:0.30 alpha:1] : [NSColor colorWithRed:0.61 green:0.26 blue:0 alpha:1];
    _tvPtEng.textColor = _darkMode ? [NSColor colorWithRed:0.38 green:1.0 blue:0.58 alpha:1] : [NSColor colorWithRed:0 green:0.38 blue:0.18 alpha:1];
    _tvKt.textColor    = _darkMode ? [NSColor colorWithRed:0.43 green:0.81 blue:1.0 alpha:1] : [NSColor colorWithRed:0 green:0.24 blue:0.58 alpha:1];
    _tvTx.textColor    = _darkMode ? [NSColor whiteColor] : [NSColor blackColor];
    _tvRx.textColor    = _darkMode ? [NSColor whiteColor] : [NSColor blackColor];
    _meterView.darkMode = _darkMode; [_meterView setNeedsDisplay:YES];
    _btnTheme.title = _darkMode ? @"Theme: Dark HC" : @"Theme: Light HC";
}

- (void)refreshOtpEng:(BOOL)uE pt:(BOOL)uP kt:(BOOL)uK ct:(BOOL)uC {
    char *buf = (char *)malloc(160000);
    if (!buf) return;
    _suppressEdit = YES;
    if (uP) { otp_format_groups(_ptDigits, _ptLen, _cb, OTP_ROLE_PT, 0, 1, "\n", buf, 160000); _tvPtNum.string = [NSString stringWithUTF8String:buf]; }
    if (uK) {
        if (_activeKeyId[0]) { snprintf(buf, 64, ";KEY-ID: %s\n", _activeKeyId); otp_format_groups(_ktDigits, _ktLen, _cb, OTP_ROLE_KT, 0, 1, "\n", buf + strlen(buf), 160000 - strlen(buf)); }
        else otp_format_groups(_ktDigits, _ktLen, _cb, OTP_ROLE_KT, 0, 1, "\n", buf, 160000);
        _tvKt.string = [NSString stringWithUTF8String:buf];
    }
    if (uC) {
        if (_cipherKeyId[0] && _ctLen > 0) { snprintf(buf, 64, ";KEY-ID: %s\n", _cipherKeyId); otp_format_groups(_ctDigits, _ctLen, _cb, OTP_ROLE_CT, 0, 1, "\n", buf + strlen(buf), 160000 - strlen(buf)); }
        else otp_format_groups(_ctDigits, _ctLen, _cb, OTP_ROLE_CT, 0, 1, "\n", buf, 160000);
        _tvCt.string = [NSString stringWithUTF8String:buf];
    }
    if (uE) { otp_decode_digits(_cb, _ptDigits, _ptLen, buf, 160000); _tvPtEng.string = [NSString stringWithUTF8String:buf]; }
    _suppressEdit = NO; free(buf);

    if (_activeKeyId[0]) {
        int idx = kb_find_by_id(&_kb, _activeKeyId);
        _activeKeyLabel.stringValue = [NSString stringWithFormat:@"KEY: %s [%s]",
            _activeKeyId, idx >= 0 ? kb_status_name(_kb.entries[idx].status) : "EXTERNAL"];
    } else _activeKeyLabel.stringValue = @"KEY: CUSTOM / UNTRACKED";
}

/* NSTableViewDataSource */
- (NSInteger)numberOfRowsInTableView:(NSTableView *)tv { (void)tv; return (NSInteger)_kb.count; }
- (id)tableView:(NSTableView *)tv objectValueForTableColumn:(NSTableColumn *)col row:(NSInteger)row {
    (void)tv;
    if (row < 0 || (size_t)row >= _kb.count) return @"";
    const kb_entry_t *e = &_kb.entries[row];
    if ([col.identifier isEqualToString:@"id"])     return [NSString stringWithUTF8String:e->id];
    if ([col.identifier isEqualToString:@"status"]) return [NSString stringWithUTF8String:kb_status_name(e->status)];
    if ([col.identifier isEqualToString:@"size"])   return [NSString stringWithFormat:@"%u grp", (unsigned)((e->digit_count+1)/2)];
    if ([col.identifier isEqualToString:@"used"])   return [NSString stringWithUTF8String:e->used_at];
    return @"";
}

- (void)loadKbIndex:(int)idx switchTab:(BOOL)sw {
    if (idx < 0 || (size_t)idx >= _kb.count) return;
    if (_kb.entries[idx].status == KB_STATUS_BURNED) return;
    memcpy(_ktDigits, _kb.entries[idx].digits, _kb.entries[idx].digit_count);
    _ktLen = _kb.entries[idx].digit_count;
    strncpy(_activeKeyId, _kb.entries[idx].id, KB_ID_MAX_LEN - 1);
    [self refreshOtpEng:NO pt:NO kt:YES ct:NO];
    if (sw) [_tabs selectTabViewItemAtIndex:1];
    [self setStatus:[NSString stringWithFormat:@"Loaded Key %s into OTP.", _activeKeyId]];
}

- (void)onKbGen:(id)s {
    static const size_t st[] = {10,25,50,100,250,500}; static const size_t gt[] = {64,128,256,512,1024,2048};
    (void)s;
    kb_generate_book(&_kb, st[[_secPopup indexOfSelectedItem]], gt[[_grpPopup indexOfSelectedItem]]);
    _activeKeyId[0] = '\0'; [self refreshKeyBook];
    [self setStatus:@"Generated new Key Book! Save & Export Partner Copy."];
}
- (void)onKbUseNext:(id)s {
    (void)s; int idx = kb_find_next_available(&_kb, _ptLen ? _ptLen : 2);
    if (idx < 0) idx = kb_find_next_available(&_kb, 2);
    if (idx >= 0) [self loadKbIndex:idx switchTab:YES];
}
- (void)onKbUseSel:(id)s { (void)s; [self loadKbIndex:(int)_kbTable.selectedRow switchTab:YES]; }
- (void)onKbSave:(id)s {
    (void)s; NSSavePanel *sp = [NSSavePanel savePanel]; sp.nameFieldStringValue = @"KEYBOOK.TXT";
    if ([sp runModal] == NSModalResponseOK) { kb_save_file(&_kb, sp.URL.path.UTF8String, 0, NULL, 0); [self setStatus:@"Saved Key Book (auto-save ON)."]; }
}
- (void)onKbPartner:(id)s {
    (void)s; NSSavePanel *sp = [NSSavePanel savePanel]; sp.nameFieldStringValue = @"KEYBOOK_PARTNER.TXT";
    if ([sp runModal] == NSModalResponseOK) { kb_save_file(&_kb, sp.URL.path.UTF8String, 1, NULL, 0); [self setStatus:@"Exported Clean Partner Copy."]; }
}
- (void)onKbLoad:(id)s {
    (void)s; NSOpenPanel *op = [NSOpenPanel openPanel];
    if ([op runModal] == NSModalResponseOK) {
        if (kb_load_file(&_kb, op.URL.path.UTF8String, NULL, 0)) { [self refreshKeyBook]; [self setStatus:@"Loaded Key Book."]; }
    }
}
- (void)onKbBurn:(id)s { (void)s; if (kb_burn_entry(&_kb, (int)_kbTable.selectedRow)) { [self refreshKeyBook]; [self setStatus:@"Burned selected key."]; } }
- (void)onAutoBurn:(id)s { (void)s; _autoBurn = !_autoBurn; _btnAutoBurn.title = _autoBurn ? @"Auto-Burn: ON" : @"Auto-Burn: OFF"; }
- (void)onKbSendRtty:(id)s {
    (void)s; int idx = (int)_kbTable.selectedRow; char *buf;
    if (idx < 0 || (size_t)idx >= _kb.count || _kb.entries[idx].status == KB_STATUS_BURNED) return;
    buf = (char *)malloc(160000);
    kb_format_with_key_id(_kb.entries[idx].digits, _kb.entries[idx].digit_count, _cb, OTP_ROLE_KT, _kb.entries[idx].id, 1, 0, "\n", buf, 160000);
    _tvTx.string = [NSString stringWithUTF8String:buf]; free(buf);
    [_tabs selectTabViewItemAtIndex:2];
}

- (void)textDidChange:(NSNotification *)n {
    if (_suppressEdit) return;
    NSTextView *tv = n.object; const char *u = tv.string.UTF8String; if (!u) return;
    if (tv == _tvPtEng) { _ptLen = otp_encode_text(_cb, u, strlen(u), _ptDigits, OTP_MAX_DIGITS); [self refreshOtpEng:NO pt:YES kt:NO ct:NO]; }
    else if (tv == _tvKt) { _ktLen = otp_parse_digits(u, strlen(u), _ktDigits, OTP_MAX_DIGITS, NULL, NULL); }
    else if (tv == _tvCt) {
        char id[KB_ID_MAX_LEN] = {0};
        _ctLen = otp_parse_digits(u, strlen(u), _ctDigits, OTP_MAX_DIGITS, NULL, NULL);
        if (kb_extract_key_id(u, strlen(u), id, sizeof(id))) strncpy(_cipherKeyId, id, KB_ID_MAX_LEN - 1);
    }
}

- (void)onEncrypt:(id)s {
    (void)s; int idx = _activeKeyId[0] ? kb_find_by_id(&_kb, _activeKeyId) : -1;
    if (idx >= 0 && !kb_can_encrypt(_kb.entries[idx].status)) {
        NSAlert *a = [[NSAlert alloc] init]; a.messageText = @"KEY REUSE BLOCKED";
        a.informativeText = @"This Key ID is already USED or BURNED! Click Next Unused Key."; [a runModal]; return;
    }
    if (_ptLen == 0 || _ktLen < _ptLen) return;
    otp_encrypt_mod10(_ptDigits, _ptLen, _ktDigits, _ktLen, _ctDigits, OTP_MAX_DIGITS);
    _ctLen = _ptLen; strncpy(_cipherKeyId, _activeKeyId, KB_ID_MAX_LEN - 1);
    if (idx >= 0) { kb_mark_used_tx(&_kb, idx, _autoBurn ? 1 : 0); [self refreshKeyBook]; }
    [self refreshOtpEng:NO pt:YES kt:YES ct:YES];
    [self setStatus:@"Encrypted & locked key as USED_TX!"];
}

- (void)onDecrypt:(id)s {
    (void)s;
    if (_cipherKeyId[0] && strcmp(_cipherKeyId, _activeKeyId) != 0) {
        int f = kb_find_by_id(&_kb, _cipherKeyId); if (f >= 0) [self loadKbIndex:f switchTab:NO];
    }
    if (_ctLen == 0 || _ktLen < _ctLen) return;
    otp_decrypt_mod10(_ctDigits, _ctLen, _ktDigits, _ktLen, _ptDigits, OTP_MAX_DIGITS);
    _ptLen = _ctLen;
    if (_activeKeyId[0]) {
        int idx = kb_find_by_id(&_kb, _activeKeyId);
        if (idx >= 0 && _kb.entries[idx].status == KB_STATUS_AVAILABLE) { kb_mark_used_rx(&_kb, idx, _autoBurn ? 1 : 0); [self refreshKeyBook]; }
    }
    [self refreshOtpEng:YES pt:YES kt:YES ct:YES];
    [self setStatus:@"Decrypted Ciphertext -> Plain English!"];
}

- (void)onSendCt:(id)s {
    (void)s; char *buf; if (_ctLen == 0) return;
    buf = (char *)malloc(160000);
    kb_format_with_key_id(_ctDigits, _ctLen, _cb, OTP_ROLE_CT, _cipherKeyId, 1, 0, "\n", buf, 160000);
    _tvTx.string = [NSString stringWithUTF8String:buf]; free(buf);
    [_tabs selectTabViewItemAtIndex:2];
}
- (void)onTxStart:(id)s { (void)s; const char *u = _tvTx.string.UTF8String; if (u && u[0]) audio_tx_start(&_tx, _reverseTones?1:0, u, strlen(u), NULL, 0); }
- (void)onTxStop:(id)s  { (void)s; audio_tx_stop(&_tx); }
- (void)onTxWav:(id)s {
    (void)s; const char *u = _tvTx.string.UTF8String; if (!u || !u[0]) return;
    NSSavePanel *sp = [NSSavePanel savePanel]; sp.nameFieldStringValue = @"rtty_output.wav";
    if ([sp runModal] == NSModalResponseOK) wav_export_rtty(sp.URL.path.UTF8String, u, strlen(u), RTTY_DEFAULT_SR, _reverseTones?1:0, NULL, 0);
}
- (void)onRxStart:(id)s { (void)s; audio_rx_start(&_rx, _reverseTones?1:0, _uosEnabled?1:0, (double)_squelchPct/100.0, NULL, 0); }
- (void)onRxStop:(id)s  { (void)s; audio_rx_stop(&_rx); }
- (void)onRxWav:(id)s {
    (void)s; NSOpenPanel *op = [NSOpenPanel openPanel];
    if ([op runModal] == NSModalResponseOK) {
        int16_t *pcm = NULL; size_t n = 0; int sr = 0;
        if (wav_load_pcm16_mono(op.URL.path.UTF8String, &pcm, &n, &sr, NULL, 0)) {
            rtty_demod_t d; mac_acc_t acc = {0};
            rtty_demod_init(&d, sr, _reverseTones?1:0, _uosEnabled?1:0, (double)_squelchPct/100.0, mac_wav_cb, &acc);
            rtty_demod_process(&d, pcm, n); free(pcm);
            if (acc.len > 0) { acc.buf[acc.len] = '\0'; _tvRx.string = [_tvRx.string stringByAppendingString:[NSString stringWithUTF8String:acc.buf]]; }
            free(acc.buf);
        }
    }
}
- (void)onRxToCt:(id)s {
    (void)s; const char *u = _tvRx.string.UTF8String; char id[KB_ID_MAX_LEN] = {0};
    otp_checkerboard_t dcb = _cb; otp_role_t dr = OTP_ROLE_UNKNOWN;
    if (!u || !u[0]) return;
    kb_extract_key_id(u, strlen(u), id, sizeof(id));
    _ctLen = otp_parse_digits(u, strlen(u), _ctDigits, OTP_MAX_DIGITS, &dcb, &dr);
    _cb = dcb; [_cbPopup selectItemAtIndex:(NSInteger)_cb];
    strncpy(_cipherKeyId, id, KB_ID_MAX_LEN - 1);
    [self refreshOtpEng:NO pt:NO kt:NO ct:YES];
    if (id[0]) { int idx = kb_find_by_id(&_kb, id); if (idx >= 0) [self loadKbIndex:idx switchTab:YES]; else [_tabs selectTabViewItemAtIndex:1]; }
    else [_tabs selectTabViewItemAtIndex:1];
}
- (void)onRxToKt:(id)s {
    (void)s; const char *u = _tvRx.string.UTF8String; char id[KB_ID_MAX_LEN] = {0};
    uint8_t d[OTP_MAX_DIGITS]; size_t dl;
    if (!u || !u[0]) return;
    kb_extract_key_id(u, strlen(u), id, sizeof(id));
    dl = otp_parse_digits(u, strlen(u), d, OTP_MAX_DIGITS, NULL, NULL);
    if (dl > 0) {
        int idx = kb_add_entry(&_kb, id[0] ? id : NULL, d, dl, KB_STATUS_AVAILABLE, "-");
        if (idx >= 0) { kb_autosave(&_kb); [self refreshKeyBook]; [self loadKbIndex:idx switchTab:YES]; }
    }
}
- (void)onTheme:(id)s { (void)s; _darkMode = !_darkMode; [self applyTheme]; }
- (void)onFont:(id)s  { (void)s; _fontIdx = (_fontIdx + 1) % 3; [self applyTheme]; }
- (void)onCbChg:(id)s { (void)s; _cb = (otp_checkerboard_t)[_cbPopup indexOfSelectedItem]; const char *u = _tvPtEng.string.UTF8String; if (u) _ptLen = otp_encode_text(_cb, u, strlen(u), _ptDigits, OTP_MAX_DIGITS); [self refreshOtpEng:NO pt:YES kt:NO ct:NO]; }
- (void)onPoll:(NSTimer *)t {
    (void)t;
    _txProg.doubleValue = audio_tx_is_running(&_tx) ? audio_tx_progress(&_tx) * 100.0 : 0.0;
    if (audio_rx_is_running(&_rx)) {
        char c[512]; size_t n = audio_rx_pop_chars(&_rx, c, sizeof(c) - 1);
        if (n > 0) { c[n] = '\0'; _tvRx.string = [_tvRx.string stringByAppendingString:[NSString stringWithUTF8String:c]]; }
        rx_telemetry_t tel; audio_rx_get_telemetry(&_rx, &tel);
        _meterView.rxRunning = YES; _meterView.markEnv = tel.mark_env; _meterView.spaceEnv = tel.space_env;
        _meterView.carrierLock = tel.carrier_detect ? YES : NO; [_meterView setNeedsDisplay:YES];
    }
}

- (void)applicationDidFinishLaunching:(NSNotification *)n {
    (void)n;
    _darkMode = YES; _fontIdx = 1; _cb = OTP_CB_CTFOX; _uosEnabled = YES; _squelchPct = 15;
    kb_init(&_kb); audio_tx_init(&_tx); audio_rx_init(&_rx);

    _window = [[NSWindow alloc] initWithContentRect:NSMakeRect(100, 100, 1180, 780)
        styleMask:(NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable|NSWindowStyleMaskResizable)
        backing:NSBackingStoreBuffered defer:NO];
    _window.title = @"OTP + RTTY + Key Tracker (macOS)";
    NSView *cv = _window.contentView;

    _btnTheme = [self mkBtn:@"Theme: Dark HC" frame:NSMakeRect(920, 742, 130, 28) action:@selector(onTheme:)];
    [cv addSubview:_btnTheme];
    [cv addSubview:[self mkBtn:@"Font" frame:NSMakeRect(1058, 742, 96, 28) action:@selector(onFont:)]];

    _tabs = [[NSTabView alloc] initWithFrame:NSMakeRect(10, 36, 1160, 700)];
    _tabs.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    [cv addSubview:_tabs];

    /* Tab 1: Key Book */
    NSTabViewItem *t1 = [[NSTabViewItem alloc] initWithIdentifier:@"kb"]; t1.label = @"1. KEY BOOK";
    NSView *v1 = [[NSView alloc] initWithFrame:NSMakeRect(0,0,1140,660)];
    _secPopup = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(10, 622, 84, 28) pullsDown:NO];
    [_secPopup addItemsWithTitles:@[@"10",@"25",@"50",@"100",@"250",@"500"]]; [_secPopup selectItemAtIndex:1];
    _grpPopup = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(102, 622, 104, 28) pullsDown:NO];
    [_grpPopup addItemsWithTitles:@[@"64",@"128",@"256",@"512",@"1024",@"2048"]]; [_grpPopup selectItemAtIndex:1];
    [v1 addSubview:_secPopup]; [v1 addSubview:_grpPopup];
    [v1 addSubview:[self mkBtn:@"Generate Book" frame:NSMakeRect(214,622,126,28) action:@selector(onKbGen:)]];
    [v1 addSubview:[self mkBtn:@"Load Book..." frame:NSMakeRect(348,622,110,28) action:@selector(onKbLoad:)]];
    [v1 addSubview:[self mkBtn:@"Save Book..." frame:NSMakeRect(466,622,110,28) action:@selector(onKbSave:)]];
    [v1 addSubview:[self mkBtn:@"Partner Copy..." frame:NSMakeRect(584,622,130,28) action:@selector(onKbPartner:)]];
    [v1 addSubview:[self mkBtn:@"Use Next AVAILABLE -> OTP" frame:NSMakeRect(10,584,200,28) action:@selector(onKbUseNext:)]];
    [v1 addSubview:[self mkBtn:@"Load Selected -> OTP" frame:NSMakeRect(218,584,154,28) action:@selector(onKbUseSel:)]];
    [v1 addSubview:[self mkBtn:@"Send Selected -> RTTY" frame:NSMakeRect(380,584,160,28) action:@selector(onKbSendRtty:)]];
    _btnAutoBurn = [self mkBtn:@"Auto-Burn: OFF" frame:NSMakeRect(548,584,126,28) action:@selector(onAutoBurn:)];
    [v1 addSubview:_btnAutoBurn];
    [v1 addSubview:[self mkBtn:@"Burn Key" frame:NSMakeRect(1010,584,116,28) action:@selector(onKbBurn:)]];

    _kbSummaryLabel = [NSTextField labelWithString:@""]; _kbSummaryLabel.frame = NSMakeRect(10, 554, 1110, 22);
    [v1 addSubview:_kbSummaryLabel];
    NSScrollView *ksv = [[NSScrollView alloc] initWithFrame:NSMakeRect(10, 10, 1116, 536)];
    ksv.hasVerticalScroller = YES;
    _kbTable = [[NSTableView alloc] initWithFrame:ksv.bounds];
    _kbTable.dataSource = self; _kbTable.delegate = self;
    for (NSArray *pair in @[@[@"id",@"Key ID",@160], @[@"status",@"Status",@160], @[@"size",@"Size",@110], @[@"used",@"Used At",@220]]) {
        NSTableColumn *c = [[NSTableColumn alloc] initWithIdentifier:pair[0]];
        c.title = pair[1]; c.width = [pair[2] doubleValue];
        [_kbTable addTableColumn:c];
    }
    ksv.documentView = _kbTable; [v1 addSubview:ksv];
    t1.view = v1; [_tabs addTabViewItem:t1];

    /* Tab 2: OTP */
    NSTabViewItem *t2 = [[NSTabViewItem alloc] initWithIdentifier:@"otp"]; t2.label = @"2. OTP WORKBENCH";
    NSView *v2 = [[NSView alloc] initWithFrame:NSMakeRect(0,0,1140,660)];
    _cbPopup = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(10,622,230,28) pullsDown:NO];
    for (int i=0;i<OTP_CB_COUNT;++i) [_cbPopup addItemWithTitle:[NSString stringWithUTF8String:otp_cb_name((otp_checkerboard_t)i)]];
    _cbPopup.target = self; _cbPopup.action = @selector(onCbChg:); [v2 addSubview:_cbPopup];
    [v2 addSubview:[self mkBtn:@"Next Unused Key" frame:NSMakeRect(248,622,134,28) action:@selector(onKbUseNext:)]];
    [v2 addSubview:[self mkBtn:@"ENCRYPT (P+K)" frame:NSMakeRect(390,622,126,28) action:@selector(onEncrypt:)]];
    [v2 addSubview:[self mkBtn:@"DECRYPT (C-K)" frame:NSMakeRect(524,622,126,28) action:@selector(onDecrypt:)]];
    [v2 addSubview:[self mkBtn:@"Send Cipher -> RTTY" frame:NSMakeRect(658,622,156,28) action:@selector(onSendCt:)]];
    _activeKeyLabel = [NSTextField labelWithString:@""]; _activeKeyLabel.frame = NSMakeRect(824, 624, 300, 22);
    [v2 addSubview:_activeKeyLabel];

    [v2 addSubview:[self mkTv:NSMakeRect(10,10,360,600) ed:YES out:&_tvCt]];
    [v2 addSubview:[self mkTv:NSMakeRect(380,315,360,295) ed:NO out:&_tvPtNum]];
    [v2 addSubview:[self mkTv:NSMakeRect(380,10,360,295) ed:YES out:&_tvPtEng]];
    [v2 addSubview:[self mkTv:NSMakeRect(750,10,376,600) ed:YES out:&_tvKt]];
    t2.view = v2; [_tabs addTabViewItem:t2];

    /* Tab 3: RTTY */
    NSTabViewItem *t3 = [[NSTabViewItem alloc] initWithIdentifier:@"rtty"]; t3.label = @"3. RTTY MODEM";
    NSView *v3 = [[NSView alloc] initWithFrame:NSMakeRect(0,0,1140,660)];
    [v3 addSubview:[self mkBtn:@"Transmit Audio" frame:NSMakeRect(10,622,130,28) action:@selector(onTxStart:)]];
    [v3 addSubview:[self mkBtn:@"Stop TX" frame:NSMakeRect(148,622,86,28) action:@selector(onTxStop:)]];
    [v3 addSubview:[self mkBtn:@"Save .WAV..." frame:NSMakeRect(242,622,116,28) action:@selector(onTxWav:)]];
    _txProg = [[NSProgressIndicator alloc] initWithFrame:NSMakeRect(920,626,200,20)];
    _txProg.indeterminate = NO; _txProg.minValue = 0; _txProg.maxValue = 100; [v3 addSubview:_txProg];
    [v3 addSubview:[self mkTv:NSMakeRect(10,390,1116,222) ed:YES out:&_tvTx]];
    [v3 addSubview:[self mkBtn:@"Start Live RX" frame:NSMakeRect(10,352,120,28) action:@selector(onRxStart:)]];
    [v3 addSubview:[self mkBtn:@"Stop RX" frame:NSMakeRect(138,352,86,28) action:@selector(onRxStop:)]];
    [v3 addSubview:[self mkBtn:@"Decode .WAV..." frame:NSMakeRect(232,352,124,28) action:@selector(onRxWav:)]];
    [v3 addSubview:[self mkBtn:@"Import RX -> Cipher (Auto-Match)" frame:NSMakeRect(364,352,226,28) action:@selector(onRxToCt:)]];
    [v3 addSubview:[self mkBtn:@"Import RX -> Key Book" frame:NSMakeRect(598,352,164,28) action:@selector(onRxToKt:)]];
    _meterView = [[RTTYMeterView alloc] initWithFrame:NSMakeRect(10,298,1116,44)]; [v3 addSubview:_meterView];
    [v3 addSubview:[self mkTv:NSMakeRect(10,10,1116,280) ed:NO out:&_tvRx]];
    t3.view = v3; [_tabs addTabViewItem:t3];

    _statusLabel = [NSTextField labelWithString:@"Ready."]; _statusLabel.frame = NSMakeRect(12, 8, 1150, 22);
    [cv addSubview:_statusLabel];

    [self applyTheme];
    kb_generate_book(&_kb, 25, 128); [self refreshKeyBook]; [self loadKbIndex:0 switchTab:NO];
    _pollTimer = [NSTimer scheduledTimerWithTimeInterval:0.04 target:self selector:@selector(onPoll:) userInfo:nil repeats:YES];
    [_window makeKeyAndOrderFront:nil]; [NSApp activateIgnoringOtherApps:YES];
}

- (void)applicationWillTerminate:(NSNotification *)n {
    (void)n; [_pollTimer invalidate]; audio_tx_destroy(&_tx); audio_rx_destroy(&_rx); kb_free(&_kb);
}
@end

int main(int argc, const char *argv[]) {
    (void)argc; (void)argv;
    @autoreleasepool {
        NSApplication *app = [NSApplication sharedApplication];
        app.activationPolicy = NSApplicationActivationPolicyRegular;
        AppDelegate *d = [[AppDelegate alloc] init]; app.delegate = d; [app run];
    }
    return 0;
}
