#include "audio_alsa.h"
#include <alsa/asoundlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TX_CHUNK_FRAMES 2048
#define RX_CHUNK_FRAMES 1024

static void set_err(char *buf, size_t len, const char *msg) {
    if (buf && len > 0) {
        strncpy(buf, msg, len - 1);
        buf[len - 1] = '\0';
    }
}

/* =========================================================================
 * Live TX (ALSA Playback -> auto-routes through PipeWire/PulseAudio on Ubuntu/Debian)
 * ========================================================================= */

static void *tx_thread_fn(void *arg) {
    audio_tx_t *tx = (audio_tx_t *)arg;
    snd_pcm_t *pcm = NULL;
    int16_t buf[TX_CHUNK_FRAMES];
    int err;

    err = snd_pcm_open(&pcm, tx->device[0] ? tx->device : "default",
                       SND_PCM_STREAM_PLAYBACK, 0);
    if (err < 0) {
        goto done;
    }
    err = snd_pcm_set_params(pcm, SND_PCM_FORMAT_S16_LE,
                             SND_PCM_ACCESS_RW_INTERLEAVED,
                             1, RTTY_DEFAULT_SR, 1, 100000);
    if (err < 0) {
        goto done;
    }

    while (!tx->stop_flag) {
        size_t got;
        int is_done;
        pthread_mutex_lock(&tx->mtx);
        got = rtty_mod_generate(&tx->mod, buf, TX_CHUNK_FRAMES);
        is_done = rtty_mod_is_done(&tx->mod);
        pthread_mutex_unlock(&tx->mtx);

        if (got > 0) {
            snd_pcm_sframes_t written = snd_pcm_writei(pcm, buf, (snd_pcm_uframes_t)got);
            if (written < 0) {
                snd_pcm_recover(pcm, (int)written, 1);
            }
        }
        if (is_done && got == 0) {
            break;
        }
    }

    if (!tx->stop_flag) {
        snd_pcm_drain(pcm);
    } else {
        snd_pcm_drop(pcm);
    }

done:
    if (pcm) snd_pcm_close(pcm);
    pthread_mutex_lock(&tx->mtx);
    rtty_mod_free(&tx->mod);
    tx->running = 0;
    pthread_mutex_unlock(&tx->mtx);
    return NULL;
}

void audio_tx_init(audio_tx_t *tx) {
    memset(tx, 0, sizeof(*tx));
    pthread_mutex_init(&tx->mtx, NULL);
}

void audio_tx_destroy(audio_tx_t *tx) {
    audio_tx_stop(tx);
    pthread_mutex_destroy(&tx->mtx);
}

int audio_tx_start(audio_tx_t *tx, const char *device, int reverse_tones,
                   const char *text, size_t text_len,
                   char *err_buf, size_t err_buf_len) {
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
    strncpy(tx->device, (device && device[0]) ? device : "default", sizeof(tx->device) - 1);
    tx->device[sizeof(tx->device) - 1] = '\0';
    tx->stop_flag = 0;
    tx->running = 1;
    pthread_mutex_unlock(&tx->mtx);

    if (pthread_create(&tx->thread, NULL, tx_thread_fn, tx) != 0) {
        pthread_mutex_lock(&tx->mtx);
        rtty_mod_free(&tx->mod);
        tx->running = 0;
        pthread_mutex_unlock(&tx->mtx);
        set_err(err_buf, err_buf_len, "Could not start TX audio thread.");
        return 0;
    }
    tx->has_thread = 1;
    return 1;
}

void audio_tx_stop(audio_tx_t *tx) {
    if (!tx) return;
    tx->stop_flag = 1;
    if (tx->has_thread) {
        pthread_join(tx->thread, NULL);
        tx->has_thread = 0;
    }
    tx->running = 0;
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
 * Live RX (ALSA Capture)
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

static void *rx_thread_fn(void *arg) {
    audio_rx_t *rx = (audio_rx_t *)arg;
    snd_pcm_t *pcm = NULL;
    int16_t buf[RX_CHUNK_FRAMES];
    int err;

    err = snd_pcm_open(&pcm, rx->device[0] ? rx->device : "default",
                       SND_PCM_STREAM_CAPTURE, 0);
    if (err < 0) goto done;

    err = snd_pcm_set_params(pcm, SND_PCM_FORMAT_S16_LE,
                             SND_PCM_ACCESS_RW_INTERLEAVED,
                             1, RTTY_DEFAULT_SR, 1, 100000);
    if (err < 0) goto done;

    while (!rx->stop_flag) {
        snd_pcm_sframes_t got;
        int rev, uos;
        double sq;

        pthread_mutex_lock(&rx->mtx);
        rev = rx->param_reverse;
        uos = rx->param_uos;
        sq  = rx->param_squelch;
        pthread_mutex_unlock(&rx->mtx);
        rtty_demod_set_params(&rx->demod, rev, uos, sq);

        got = snd_pcm_readi(pcm, buf, RX_CHUNK_FRAMES);
        if (got < 0) {
            snd_pcm_recover(pcm, (int)got, 1);
            continue;
        }
        if (got > 0) {
            rtty_demod_process(&rx->demod, buf, (size_t)got);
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
    }

done:
    if (pcm) {
        snd_pcm_drop(pcm);
        snd_pcm_close(pcm);
    }
    pthread_mutex_lock(&rx->mtx);
    memset(&rx->telemetry, 0, sizeof(rx->telemetry));
    rx->running = 0;
    pthread_mutex_unlock(&rx->mtx);
    return NULL;
}

void audio_rx_init(audio_rx_t *rx) {
    memset(rx, 0, sizeof(*rx));
    pthread_mutex_init(&rx->mtx, NULL);
}

void audio_rx_destroy(audio_rx_t *rx) {
    audio_rx_stop(rx);
    pthread_mutex_destroy(&rx->mtx);
}

int audio_rx_start(audio_rx_t *rx, const char *device,
                   int reverse_tones, int uos_enabled, double squelch,
                   char *err_buf, size_t err_buf_len) {
    audio_rx_stop(rx);

    pthread_mutex_lock(&rx->mtx);
    rx->param_reverse = reverse_tones ? 1 : 0;
    rx->param_uos     = uos_enabled ? 1 : 0;
    rx->param_squelch = squelch;
    rx->ring_head = rx->ring_tail = 0;
    memset(&rx->telemetry, 0, sizeof(rx->telemetry));
    strncpy(rx->device, (device && device[0]) ? device : "default", sizeof(rx->device) - 1);
    rx->device[sizeof(rx->device) - 1] = '\0';
    rtty_demod_init(&rx->demod, RTTY_DEFAULT_SR, reverse_tones, uos_enabled,
                    squelch, rx_on_char, rx);
    rx->stop_flag = 0;
    rx->running = 1;
    pthread_mutex_unlock(&rx->mtx);

    if (pthread_create(&rx->thread, NULL, rx_thread_fn, rx) != 0) {
        rx->running = 0;
        set_err(err_buf, err_buf_len, "Could not start RX capture thread.");
        return 0;
    }
    rx->has_thread = 1;
    return 1;
}

void audio_rx_stop(audio_rx_t *rx) {
    if (!rx) return;
    rx->stop_flag = 1;
    if (rx->has_thread) {
        pthread_join(rx->thread, NULL);
        rx->has_thread = 0;
    }
    rx->running = 0;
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
