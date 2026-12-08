#ifndef AUDIO_ALSA_H
#define AUDIO_ALSA_H

#include <stddef.h>
#include <stdint.h>
#include <pthread.h>
#include "../../core/rtty_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RX_RING_CAPACITY 8192

typedef struct {
    double mark_env;
    double space_env;
    double signal_level;
    double tone_quality;
    double discriminator;
    int carrier_detect;
    int shift_state;
} rx_telemetry_t;

typedef struct {
    pthread_t thread;
    pthread_mutex_t mtx;
    int has_thread;
    volatile int stop_flag;
    volatile int running;
    char device[64];
    rtty_mod_t mod;
} audio_tx_t;

typedef struct {
    pthread_t thread;
    pthread_mutex_t mtx;
    int has_thread;
    volatile int stop_flag;
    volatile int running;
    char device[64];
    rtty_demod_t demod;

    int param_reverse;
    int param_uos;
    double param_squelch;

    char char_ring[RX_RING_CAPACITY];
    size_t ring_head;
    size_t ring_tail;
    rx_telemetry_t telemetry;
} audio_rx_t;

void audio_tx_init(audio_tx_t *tx);
void audio_tx_destroy(audio_tx_t *tx);
int  audio_tx_start(audio_tx_t *tx, const char *device, int reverse_tones,
                    const char *text, size_t text_len,
                    char *err_buf, size_t err_buf_len);
void audio_tx_stop(audio_tx_t *tx);
int  audio_tx_is_running(audio_tx_t *tx);
double audio_tx_progress(audio_tx_t *tx);

void audio_rx_init(audio_rx_t *rx);
void audio_rx_destroy(audio_rx_t *rx);
int  audio_rx_start(audio_rx_t *rx, const char *device,
                    int reverse_tones, int uos_enabled, double squelch,
                    char *err_buf, size_t err_buf_len);
void audio_rx_stop(audio_rx_t *rx);
int  audio_rx_is_running(audio_rx_t *rx);
void audio_rx_set_params(audio_rx_t *rx, int reverse_tones, int uos_enabled, double squelch);
size_t audio_rx_pop_chars(audio_rx_t *rx, char *out_buf, size_t max_len);
void audio_rx_get_telemetry(audio_rx_t *rx, rx_telemetry_t *out);

#ifdef __cplusplus
}
#endif

#endif /* AUDIO_ALSA_H */
