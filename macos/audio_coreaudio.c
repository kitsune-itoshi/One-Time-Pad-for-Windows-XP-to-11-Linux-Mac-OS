#include "audio_coreaudio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TX_BUF_FRAMES 2048
#define RX_BUF_FRAMES 1024

static void set_err(char *buf, size_t len, const char *msg) {
    if (buf && len > 0) {
        strncpy(buf, msg, len - 1);
        buf[len - 1] = '\0';
    }
}

static AudioStreamBasicDescription make_pcm_asbd(void) {
    AudioStreamBasicDescription fmt;
    memset(&fmt, 0, sizeof(fmt));
    fmt.mSampleRate       = (Float64)RTTY_DEFAULT_SR;
    fmt.mFormatID         = kAudioFormatLinearPCM;
    fmt.mFormatFlags      = kLinearPCMFormatFlagIsSignedInteger | kLinearPCMFormatFlagIsPacked;
    fmt.mFramesPerPacket  = 1;
    fmt.mChannelsPerFrame = 1;
    fmt.mBitsPerChannel   = 16;
    fmt.mBytesPerFrame    = 2;
    fmt.mBytesPerPacket   = 2;
    return fmt;
}

/* =========================================================================
 * AudioQueue TX (Playback)
 * ========================================================================= */

static void tx_aq_callback(void *user_data, AudioQueueRef aq, AudioQueueBufferRef buf) {
    audio_tx_t *tx = (audio_tx_t *)user_data;
    size_t got = 0;

    if (tx->stop_flag) return;

    pthread_mutex_lock(&tx->mtx);
    got = rtty_mod_generate(&tx->mod, (int16_t *)buf->mAudioData, TX_BUF_FRAMES);
    pthread_mutex_unlock(&tx->mtx);

    if (got > 0) {
        buf->mAudioDataByteSize = (UInt32)(got * sizeof(int16_t));
        AudioQueueEnqueueBuffer(aq, buf, 0, NULL);
    } else {
        tx->running = 0;
        AudioQueueStop(aq, false);
    }
}

void audio_tx_init(audio_tx_t *tx) {
    memset(tx, 0, sizeof(*tx));
    pthread_mutex_init(&tx->mtx, NULL);
}

void audio_tx_destroy(audio_tx_t *tx) {
    audio_tx_stop(tx);
    pthread_mutex_destroy(&tx->mtx);
}

int audio_tx_start(audio_tx_t *tx, int reverse_tones,
                   const char *text, size_t text_len,
                   char *err_buf, size_t err_buf_len) {
    AudioStreamBasicDescription fmt = make_pcm_asbd();
    OSStatus st;
    int i;

    audio_tx_stop(tx);
    if (!text || text_len == 0) {
        set_err(err_buf, err_buf_len, "No text to transmit.");
        return 0;
    }

    pthread_mutex_lock(&tx->mtx);
    if (!rtty_mod_init(&tx->mod, RTTY_DEFAULT_SR, reverse_tones, text, text_len) ||
        rtty_mod_is_done(&tx->mod)) {
        rtty_mod_free(&tx->mod);
        pthread_mutex_unlock(&tx->mtx);
        set_err(err_buf, err_buf_len, "Failed to initialize RTTY modulator.");
        return 0;
    }
    tx->stop_flag = 0;
    tx->running = 1;
    pthread_mutex_unlock(&tx->mtx);

    st = AudioQueueNewOutput(&fmt, tx_aq_callback, tx, NULL, NULL, 0, &tx->queue);
    if (st != noErr) {
        pthread_mutex_lock(&tx->mtx);
        rtty_mod_free(&tx->mod);
        tx->running = 0;
        pthread_mutex_unlock(&tx->mtx);
        set_err(err_buf, err_buf_len, "Could not open macOS CoreAudio output queue.");
        return 0;
    }

    for (i = 0; i < 4; ++i) {
        AudioQueueAllocateBuffer(tx->queue, TX_BUF_FRAMES * sizeof(int16_t), &tx->bufs[i]);
        tx_aq_callback(tx, tx->queue, tx->bufs[i]);
    }
    AudioQueueStart(tx->queue, NULL);
    return 1;
}

void audio_tx_stop(audio_tx_t *tx) {
    if (!tx) return;
    tx->stop_flag = 1;
    if (tx->queue) {
        AudioQueueStop(tx->queue, true);
        AudioQueueDispose(tx->queue, true);
        tx->queue = NULL;
    }
    pthread_mutex_lock(&tx->mtx);
    rtty_mod_free(&tx->mod);
    tx->running = 0;
    pthread_mutex_unlock(&tx->mtx);
}

int audio_tx_is_running(audio_tx_t *tx) {
    return (tx && tx->running);
}

double audio_tx_progress(audio_tx_t *tx) {
    double p = 0.0;
    if (!tx) return 0.0;
    pthread_mutex_lock(&tx->mtx);
    p = rtty_mod_progress(&tx->mod);
    pthread_mutex_unlock(&tx->mtx);
    return p;
}

/* =========================================================================
 * AudioQueue RX (Capture)
 * ========================================================================= */

static void rx_on_char(char ch, void *ud) {
    audio_rx_t *rx = (audio_rx_t *)ud;
    size_t next;
    pthread_mutex_lock(&rx->mtx);
    next = (rx->ring_head + 1) % RX_RING_CAPACITY;
    if (next != rx->ring_tail) {
        rx->char_ring[rx->ring_head] = ch;
        rx->ring_head = next;
    }
    pthread_mutex_unlock(&rx->mtx);
}

static void rx_aq_callback(void *user_data, AudioQueueRef aq, AudioQueueBufferRef buf,
                           const AudioTimeStamp *start_time, UInt32 num_packets,
                           const AudioStreamPacketDescription *pkt_desc) {
    audio_rx_t *rx = (audio_rx_t *)user_data;
    int rev, uos;
    double sq;
    size_t samples = buf->mAudioDataByteSize / sizeof(int16_t);
    (void)start_time; (void)num_packets; (void)pkt_desc;

    if (rx->stop_flag) return;

    pthread_mutex_lock(&rx->mtx);
    rev = rx->param_reverse;
    uos = rx->param_uos;
    sq  = rx->param_squelch;
    pthread_mutex_unlock(&rx->mtx);
    rtty_demod_set_params(&rx->demod, rev, uos, sq);

    if (samples > 0) {
        rtty_demod_process(&rx->demod, (const int16_t *)buf->mAudioData, samples);
        pthread_mutex_lock(&rx->mtx);
        rx->telemetry.mark_env       = rx->demod.mark_env;
        rx->telemetry.space_env      = rx->demod.space_env;
        rx->telemetry.signal_level   = rx->demod.signal_level;
        rx->telemetry.tone_quality   = rx->demod.tone_quality;
        rx->telemetry.discriminator  = rx->demod.discriminator;
        rx->telemetry.carrier_detect = rx->demod.carrier_detect;
        rx->telemetry.shift_state    = rx->demod.shift_state;
        pthread_mutex_unlock(&rx->mtx);
    }

    if (!rx->stop_flag) {
        AudioQueueEnqueueBuffer(aq, buf, 0, NULL);
    }
}

void audio_rx_init(audio_rx_t *rx) {
    memset(rx, 0, sizeof(*rx));
    pthread_mutex_init(&rx->mtx, NULL);
}

void audio_rx_destroy(audio_rx_t *rx) {
    audio_rx_stop(rx);
    pthread_mutex_destroy(&rx->mtx);
}

int audio_rx_start(audio_rx_t *rx, int reverse_tones, int uos_enabled, double squelch,
                   char *err_buf, size_t err_buf_len) {
    AudioStreamBasicDescription fmt = make_pcm_asbd();
    OSStatus st;
    int i;

    audio_rx_stop(rx);

    pthread_mutex_lock(&rx->mtx);
    rx->param_reverse = reverse_tones ? 1 : 0;
    rx->param_uos     = uos_enabled ? 1 : 0;
    rx->param_squelch = squelch;
    rx->ring_head = rx->ring_tail = 0;
    memset(&rx->telemetry, 0, sizeof(rx->telemetry));
    rtty_demod_init(&rx->demod, RTTY_DEFAULT_SR, reverse_tones, uos_enabled,
                    squelch, rx_on_char, rx);
    rx->stop_flag = 0;
    rx->running = 1;
    pthread_mutex_unlock(&rx->mtx);

    st = AudioQueueNewInput(&fmt, rx_aq_callback, rx, NULL, NULL, 0, &rx->queue);
    if (st != noErr) {
        rx->running = 0;
        set_err(err_buf, err_buf_len,
                "Could not open macOS audio input. Check System Settings -> Privacy -> Microphone.");
        return 0;
    }

    for (i = 0; i < 6; ++i) {
        AudioQueueAllocateBuffer(rx->queue, RX_BUF_FRAMES * sizeof(int16_t), &rx->bufs[i]);
        AudioQueueEnqueueBuffer(rx->queue, rx->bufs[i], 0, NULL);
    }
    AudioQueueStart(rx->queue, NULL);
    return 1;
}

void audio_rx_stop(audio_rx_t *rx) {
    if (!rx) return;
    rx->stop_flag = 1;
    if (rx->queue) {
        AudioQueueStop(rx->queue, true);
        AudioQueueDispose(rx->queue, true);
        rx->queue = NULL;
    }
    pthread_mutex_lock(&rx->mtx);
    memset(&rx->telemetry, 0, sizeof(rx->telemetry));
    rx->running = 0;
    pthread_mutex_unlock(&rx->mtx);
}

int audio_rx_is_running(audio_rx_t *rx) {
    return (rx && rx->running);
}

void audio_rx_set_params(audio_rx_t *rx, int reverse_tones, int uos_enabled, double squelch) {
    if (!rx) return;
    pthread_mutex_lock(&rx->mtx);
    rx->param_reverse = reverse_tones ? 1 : 0;
    rx->param_uos     = uos_enabled ? 1 : 0;
    rx->param_squelch = squelch;
    pthread_mutex_unlock(&rx->mtx);
}

size_t audio_rx_pop_chars(audio_rx_t *rx, char *out_buf, size_t max_len) {
    size_t n = 0;
    if (!rx || !out_buf || max_len == 0) return 0;
    pthread_mutex_lock(&rx->mtx);
    while (n < max_len && rx->ring_tail != rx->ring_head) {
        out_buf[n++] = rx->char_ring[rx->ring_tail];
        rx->ring_tail = (rx->ring_tail + 1) % RX_RING_CAPACITY;
    }
    pthread_mutex_unlock(&rx->mtx);
    return n;
}

void audio_rx_get_telemetry(audio_rx_t *rx, rx_telemetry_t *out) {
    if (!rx || !out) return;
    pthread_mutex_lock(&rx->mtx);
    *out = rx->telemetry;
    pthread_mutex_unlock(&rx->mtx);
}
