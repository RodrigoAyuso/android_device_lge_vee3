/* SPDX-License-Identifier: Apache-2.0
 * Diagnostic for the vee3 Tavarua FM receiver, not a production app.
 * Receive-only tuning, muted audio-session and isolated headset tests.
 * No transmit or firmware changes.
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <linux/videodev2.h>
#include <linux/msm_audio.h>
#include <unistd.h>
#ifdef __ANDROID__
#include <sys/system_properties.h>
#endif

/* Tavarua ABI in kernel/lge/msm7x27a-common/include/media/tavarua.h. */
#define TAV_STATE     (V4L2_CID_PRIVATE_BASE + 4)
#define TAV_REGION    (V4L2_CID_PRIVATE_BASE + 7)
#define TAV_EMPHASIS  (V4L2_CID_PRIVATE_BASE + 12)
#define TAV_RDS_STD   (V4L2_CID_PRIVATE_BASE + 13)
#define TAV_SPACING   (V4L2_CID_PRIVATE_BASE + 14)
#define TAV_RDSON     (V4L2_CID_PRIVATE_BASE + 15)
#define TAV_PS_BUFFER 3U /* TAVARUA_BUF_PS_RDS; never wait on EVENTS. */
#define TAV_ANTENNA   (V4L2_CID_PRIVATE_BASE + 18)
#define TAV_SOFT_MUTE (V4L2_CID_PRIVATE_BASE + 30)
#define TAV_AUDIO_PATH (V4L2_CID_PRIVATE_BASE + 41)
#define TAV_RX 1
#define TAV_OFF 0
/* CAF Brazil receiver profile, 200 kHz spacing. */
#define BAND_LOW_KHZ 87500U
#define BAND_HIGH_KHZ 107900U
#define BAND_STEP_KHZ 200U
#define TUNE_MULT 16U  /* V4L2_TUNER_CAP_LOW: 62.5 Hz per unit. */

static const char device[] = "/dev/radio0";
static const char audio_device[] = "/dev/msm_fm";
static volatile sig_atomic_t interrupted;

static void on_signal(int sig)
{
    (void)sig;
    interrupted = 1;
}

static void report_error(const char *op)
{
    int error = errno;
    fprintf(stderr, "%s: FAIL errno=%d (%s)\n", op, error, strerror(error));
}

static int query(int fd, unsigned long request, void *arg)
{
    int result;
    do {
        result = ioctl(fd, request, arg);
    } while (result == -1 && errno == EINTR && !interrupted);
    return result;
}

static int set_control(int fd, unsigned id, int value, const char *label)
{
    struct v4l2_control c;
    memset(&c, 0, sizeof(c));
    c.id = id;
    c.value = value;
    if (query(fd, VIDIOC_S_CTRL, &c) < 0) {
        report_error(label);
        return -1;
    }
    printf("%s: OK\n", label);
    return 0;
}

static int get_tuner(int fd, struct v4l2_tuner *tuner)
{
    memset(tuner, 0, sizeof(*tuner));
    tuner->index = 0;
    if (query(fd, VIDIOC_G_TUNER, tuner) < 0) {
        report_error("VIDIOC_G_TUNER");
        return -1;
    }
    return 0;
}

static void print_tuner(const struct v4l2_tuner *tuner)
{
    int rmssi = (int)tuner->signal;
    /* Legacy driver returns an 8-bit RMSSI register through a 32-bit
     * signal field. Some ARM builds promote unsigned char to int. */
    if (rmssi >= 128 && rmssi <= 255)
        rmssi -= 256;
    printf("G_TUNER: name=%.32s type=%u capability=0x%x "
           "rangelow=%u rangehigh=%u signal_raw=%d rmssi_raw_signed=%d audmode=%u\n",
           (const char *)tuner->name, (unsigned)tuner->type,
           (unsigned)tuner->capability, (unsigned)tuner->rangelow,
           (unsigned)tuner->rangehigh, (int)tuner->signal,
           rmssi, (unsigned)tuner->audmode);
}

static int supported_tuner(const struct v4l2_tuner *tuner)
{
    if (tuner->type != V4L2_TUNER_RADIO ||
        !(tuner->capability & V4L2_TUNER_CAP_LOW)) {
        fputs("Expected Tavarua radio with 62.5 Hz frequency units.\n", stderr);
        return 0;
    }
    return 1;
}

static int parse_freq(const char *s, unsigned *khz)
{
    char *end = NULL;
    unsigned long val;
    const char *p;
    if (*s == '\0')
        return -1;
    for (p = s; *p; ++p)
        if (*p < '0' || *p > '9')
            return -1;
    errno = 0;
    val = strtoul(s, &end, 10);
    if (errno || !end || *end || val < BAND_LOW_KHZ ||
        val > BAND_HIGH_KHZ || (val - BAND_LOW_KHZ) % BAND_STEP_KHZ)
        return -1;
    *khz = (unsigned)val;
    return 0;
}

static int tune_receiver(int fd, unsigned khz, int *rx_attempted)
{
    struct v4l2_tuner tuner;
    struct v4l2_control state;
    struct v4l2_frequency freq;
    struct timespec settle = {0, 300000000L};
    int i;

    /* Record attempt before the ioctl: a failed start may be partial. */
    *rx_attempted = 1;
    if (set_control(fd, TAV_STATE, TAV_RX, "RX on") < 0 || interrupted)
        return -1;
    memset(&state, 0, sizeof(state));
    state.id = TAV_STATE;
    if (query(fd, VIDIOC_G_CTRL, &state) < 0) {
        report_error("RX state");
        return -1;
    }
    printf("RX state: %d\n", (int)state.value);
    if (state.value != TAV_RX)
        return -1;

    if (set_control(fd, V4L2_CID_AUDIO_MUTE, 3, "RX mute") < 0 ||
        set_control(fd, TAV_EMPHASIS, 1, "CAF profile emphasis") < 0 ||
        set_control(fd, TAV_RDS_STD, 1, "CAF profile RDS standard") < 0 ||
        set_control(fd, TAV_SPACING, 0, "CAF profile 200 kHz spacing") < 0 ||
        interrupted)
        return -1;

    if (get_tuner(fd, &tuner) < 0 || !supported_tuner(&tuner) || interrupted)
        return -1;
    /* Preserve the driver's audio mode; set only the regional band. */
    tuner.rangelow = BAND_LOW_KHZ * TUNE_MULT;
    tuner.rangehigh = BAND_HIGH_KHZ * TUNE_MULT;
    memset(tuner.reserved, 0, sizeof(tuner.reserved));
    if (query(fd, VIDIOC_S_TUNER, &tuner) < 0) {
        report_error("VIDIOC_S_TUNER");
        return -1;
    }
    puts("S_TUNER: OK");
    /* Qualcomm region US enum is also used by the CAF Brazil profile. */
    if (set_control(fd, TAV_REGION, 0, "Region apply") < 0 || interrupted)
        return -1;
    if (get_tuner(fd, &tuner) < 0 || !supported_tuner(&tuner) || interrupted)
        return -1;
    print_tuner(&tuner);
    if (tuner.rangelow != BAND_LOW_KHZ * TUNE_MULT ||
        tuner.rangehigh != BAND_HIGH_KHZ * TUNE_MULT) {
        fputs("Band readback does not match requested band.\n", stderr);
        return -1;
    }
    printf("Band verified: %u-%u kHz\n", BAND_LOW_KHZ, BAND_HIGH_KHZ);

    memset(&freq, 0, sizeof(freq));
    freq.tuner = 0;
    freq.type = V4L2_TUNER_RADIO;
    freq.frequency = khz * TUNE_MULT;
    printf("Tune request: %u kHz\n", khz);
    if (query(fd, VIDIOC_S_FREQUENCY, &freq) < 0) {
        report_error("VIDIOC_S_FREQUENCY");
        return -1;
    }
    puts("S_FREQUENCY: OK");
    memset(&freq, 0, sizeof(freq));
    freq.tuner = 0;
    freq.type = V4L2_TUNER_RADIO;
    if (query(fd, VIDIOC_G_FREQUENCY, &freq) < 0) {
        report_error("VIDIOC_G_FREQUENCY");
        return -1;
    }
    printf("Frequency readback: %.3f MHz (raw=%u)\n",
           (double)freq.frequency / (1000U * TUNE_MULT),
           (unsigned)freq.frequency);
    if (freq.frequency != khz * TUNE_MULT || interrupted) {
        fputs("Tune readback mismatch or interrupted.\n", stderr);
        return -1;
    }
    puts("Tune verified: YES");
    for (i = 0; i < 3; ++i) {
        if (interrupted)
            return -1;
        if (nanosleep(&settle, NULL) != 0) {
            report_error("nanosleep");
            return -1;
        }
        if (get_tuner(fd, &tuner) < 0)
            return -1;
        printf("Sample %d: ", i + 1);
        print_tuner(&tuner);
    }
    puts("RMSSI values are raw; station reception/audio not established by these alone.");
    return interrupted ? -1 : 0;
}

/* Validate the FM DSP session independently from CAD routing.
 * Called only after successful frequency readback, with RX muted.
 * audio_fm.c implements START/STOP and disables its session on close;
 * it does not expose a PCM read stream on this device.
 */
static int test_audio_session(void)
{
    int fd, rc = 0;
    struct timespec duration = {2, 0};

    if (interrupted)
        return -1;
    puts("FM audio test: muted DSP session only");
    fd = open(audio_device, O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        report_error("msm_fm open");
        return -1;
    }
    puts("msm_fm open: OK");

    if (interrupted) {
        rc = -1;
    } else if (query(fd, AUDIO_START, NULL) < 0) {
        report_error("msm_fm AUDIO_START");
        rc = -1;
    } else {
        puts("msm_fm AUDIO_START: OK");
        if (nanosleep(&duration, NULL) != 0) {
            report_error("FM audio wait");
            rc = -1;
        }
    }

    /* Stop even after a failed or interrupted start, then close the fd.
     * Closing is also the kernel's session-release path. */
    if (query(fd, AUDIO_STOP, NULL) < 0) {
        report_error("msm_fm AUDIO_STOP");
        rc = -1;
    } else {
        puts("msm_fm AUDIO_STOP: OK");
    }
    if (close(fd) != 0) {
        report_error("msm_fm close");
        rc = -1;
    } else {
        puts("msm_fm close: OK");
    }
    if (interrupted)
        rc = -1;
    if (rc == 0)
        puts("FM audio session verified: YES (audibility not tested)");
    return rc;
}

/* Diagnostic only: audioserver must be stopped to release its exclusive
 * CAD fd. Never select a loudspeaker or capture audio from a mic. */
static int headset_present(void)
{
    char state[16] = {0};
    int fd = open("/sys/class/switch/h2w/state", O_RDONLY | O_CLOEXEC);
    ssize_t n;
    int ok;
    if (fd < 0) {
        report_error("headset state open");
        return 0;
    }
    n = read(fd, state, sizeof(state) - 1);
    ok = close(fd) == 0;
    return ok && n > 0 &&
        (!strcmp(state, "1\n") || !strcmp(state, "2\n") ||
         !strcmp(state, "1") || !strcmp(state, "2"));
}

static int listen_preflight(void)
{
#ifdef __ANDROID__
    char state[PROP_VALUE_MAX] = {0};
    if (__system_property_get("init.svc.audioserver", state) <= 0 ||
        strcmp(state, "stopped")) {
        fputs("Audioserver must be stopped; use listen-test.sh.\n", stderr);
        return -1;
    }
#endif
    if (geteuid() != 0 || !headset_present()) {
        fputs("Listen test requires root and connected wired headphones.\n", stderr);
        return -1;
    }
    return interrupted ? -1 : 0;
}

enum listen_mode { LISTEN_BASELINE = 1, LISTEN_SOFT, LISTEN_CAF, LISTEN_ANALOG, LISTEN_ANALOG_CODEC };

struct listen_endpoints {
    int fm, analog, analog_codec, none, normal, mic;
};

static int find_endpoints(int fd, struct listen_endpoints *ep, enum listen_mode mode)
{
    unsigned count = 0, i;
    ep->fm = ep->analog = ep->analog_codec = ep->none = ep->normal = ep->mic = -1;
    if (query(fd, CAD_GET_NUM_ENDPOINTS, &count) < 0) {
        report_error("CAD_GET_NUM_ENDPOINTS");
        return -1;
    }
    if (!count || count > 256) {
        fputs("Invalid CAD endpoint count.\n", stderr);
        return -1;
    }
    for (i = 0; i < count; ++i) {
        struct msm_cad_endpoint item;
        memset(&item, 0, sizeof(item));
        item.id = (int)i;
        if (interrupted)
            return -1;
        if (query(fd, CAD_GET_ENDPOINT, &item) < 0) {
            report_error("CAD_GET_ENDPOINT");
            return -1;
        }
        item.name[sizeof(item.name) - 1] = '\0';
        if (!strcmp(item.name, "FM_DIGITAL_HEADSET_SPKR_STEREO"))
            ep->fm = item.id;
        else if (!strcmp(item.name, "LP_FM_HEADSET_SPKR_STEREO_RX"))
            ep->analog = item.id;
        else if (!strcmp(item.name, "LP_FM_HEADSET_SPKR_STEREO_PLUS_HEADSET_SPKR_STEREO_RX"))
            ep->analog_codec = item.id;
        else if (!strcmp(item.name, "NONE"))
            ep->none = item.id;
        else if (!strcmp(item.name, "HEADSET_SPKR_MONO"))
            ep->normal = item.id;
        else if (!strcmp(item.name, "HEADSET_MIC"))
            ep->mic = item.id;
    }
    if ((mode == LISTEN_ANALOG ? ep->analog < 0 :
         mode == LISTEN_ANALOG_CODEC ? ep->analog_codec < 0 : ep->fm < 0) ||
        ep->none < 0 || ep->normal < 0 || ep->mic < 0) {
        fputs("Required named CAD endpoints unavailable.\n", stderr);
        return -1;
    }
    printf("CAD endpoints: FM digital=%d FM analog=%d analog+codec=%d NONE=%d normal=%d mic=%d\n",
           ep->fm, ep->analog, ep->analog_codec, ep->none, ep->normal, ep->mic);
    return 0;
}

static int cad_route(int fd, int rx, int tx, enum cad_device_path_type path,
                     int mute, int tx_mute, const char *label)
{
    struct msm_cad_device_config config;
    memset(&config, 0, sizeof(config));
    config.device.rx_device = (uint32_t)rx;
    config.device.tx_device = (uint32_t)tx;
    config.device.pathtype = path;
    config.ear_mute = (uint32_t)mute;
    config.mic_mute = (uint32_t)tx_mute;
    if (query(fd, CAD_SET_DEVICE, &config) < 0) {
        report_error(label);
        return -1;
    }
    printf("%s: OK\n", label);
    return 0;
}

/* The old kernel's CAD_SET_VOLUME handler has a wrong source field;
 * its existing sysfs volume handler uses the correct endpoint fields.
 * Do not use the broken ioctl or change permissions as a fallback. */
static int cad_low_volume(int rx, int tx, unsigned volume)
{
    char command[64];
    int fd, n, rc = 0;
    ssize_t written;
    /* A bounded diagnostic, not a general mixer or a volume sweep. */
    if (volume < 1 || volume > 3)
        return -1;
    n = snprintf(command, sizeof(command), "%d %d %d %u\n",
                 rx, tx, SND_METHOD_VOICE, volume);
    if (n <= 0 || (size_t)n >= sizeof(command))
        return -1;
    fd = open("/sys/class/misc/msm_cad/volume", O_WRONLY | O_CLOEXEC);
    if (fd < 0) {
        report_error("CAD volume sysfs open");
        return -1;
    }
    written = write(fd, command, (size_t)n);
    if (written != n) {
        if (written < 0)
            report_error("CAD volume sysfs write");
        else
            fputs("CAD volume: incomplete write\n", stderr);
        rc = -1;
    }
    if (close(fd) != 0) {
        report_error("CAD volume sysfs close");
        rc = -1;
    }
    if (!rc)
        printf("CAD volume request (%u): OK; actual gain unverified\n", volume);
    return rc;
}

static int read_control(int fd, unsigned id, const char *label, int *value)
{
    struct v4l2_control ctrl;
    memset(&ctrl, 0, sizeof(ctrl));
    ctrl.id = id;
    if (query(fd, VIDIOC_G_CTRL, &ctrl) < 0) {
        report_error(label);
        return -1;
    }
    *value = ctrl.value;
    printf("%s: %d (driver readback)\n", label, *value);
    return 0;
}

static int test_listen(int radiofd, enum listen_mode mode, unsigned volume)
{
    struct listen_endpoints ep;
    int cad = -1, audio = -1, route_attempted = 0, rc = -1, i;
    int analog = mode == LISTEN_ANALOG || mode == LISTEN_ANALOG_CODEC;
    int rx, mute_readback, antenna;
    int tx_unmute = mode == LISTEN_CAF || analog;
    /* CAF uses loopback for 25, but RX_TX for analog plus codec (57). */
    enum cad_device_path_type path = mode == LISTEN_ANALOG ?
        CAD_DEVICE_PATH_LB : CAD_DEVICE_PATH_RX_TX;
    const struct timespec interval = {0, 250000000L};

    if (listen_preflight() < 0)
        return -1;
    cad = open("/dev/msm_cad", O_RDWR | O_CLOEXEC);
    if (cad < 0) {
        report_error("msm_cad open");
        return -1;
    }
    puts("msm_cad open: OK");
    if (find_endpoints(cad, &ep, mode) < 0 || interrupted)
        goto cleanup;
    rx = mode == LISTEN_ANALOG ? ep.analog :
        mode == LISTEN_ANALOG_CODEC ? ep.analog_codec : ep.fm;
    printf("Listen profile=%d (1=baseline, 2=soft mute off, 3=CAF, 4=analog, 5=analog+codec) volume=%u\n", mode, volume);
    /* The driver caches antenna/mute state. This cannot prove RF or I2S. */
    (void)read_control(radiofd, TAV_ANTENNA, "Antenna selection", &antenna);
    if (set_control(radiofd, TAV_AUDIO_PATH, analog ? 1 : 0,
                    analog ? "FM analog audio path" : "FM digital audio path") < 0)
        goto cleanup;
    if (mode != LISTEN_BASELINE &&
        set_control(radiofd, TAV_SOFT_MUTE, 0, "Tavarua soft mute disable") < 0)
        goto cleanup;
    route_attempted = 1;
    if (cad_route(cad, rx, ep.none, path, SND_MUTE_MUTED, SND_MUTE_MUTED,
                  "CAD FM route muted") < 0 ||
        cad_low_volume(rx, ep.none, volume) < 0 || interrupted || !headset_present())
        goto cleanup;
    if (!analog) {
        audio = open(audio_device, O_RDWR | O_CLOEXEC);
        if (audio < 0) {
            report_error("msm_fm open");
            goto cleanup;
        }
        if (query(audio, AUDIO_START, NULL) < 0) {
            report_error("msm_fm AUDIO_START");
            goto cleanup;
        }
        puts("msm_fm AUDIO_START: OK");
    } else {
        puts("Analog headset path: no msm_fm DSP session requested.");
    }
    if (cad_low_volume(rx, ep.none, volume) < 0 || listen_preflight() < 0)
        goto cleanup;
    /* CAF unblocks both path gates for FM. This test NEVER selects a
     * physical TX endpoint while the TX gate is open: it is NONE.
     * No PCM capture or voice call is started. */
    if (tx_unmute)
        puts("CAF FM TX path gate: unmuted only with TX endpoint NONE");
    if (cad_route(cad, rx, ep.none, path, SND_MUTE_UNMUTED,
                  tx_unmute ? SND_MUTE_UNMUTED : SND_MUTE_MUTED,
                  "CAD FM unmute") < 0 ||
        interrupted || !headset_present() ||
        set_control(radiofd, V4L2_CID_AUDIO_MUTE, 0, "RX unmute") < 0 ||
        read_control(radiofd, V4L2_CID_AUDIO_MUTE, "RX hard mute", &mute_readback) < 0 ||
        mute_readback != 0)
        goto cleanup;
    puts("LISTEN: eight seconds, wired headset only; report audible sound manually.");
    for (i = 0; i < 32; ++i) {
        if (interrupted || !headset_present()) {
            fputs("Listen test interrupted or headset removed.\n", stderr);
            goto cleanup;
        }
        if (nanosleep(&interval, NULL) != 0) {
            report_error("listen wait");
            goto cleanup;
        }
    }
    rc = 0;

cleanup:
    if (route_attempted) {
        if (set_control(radiofd, V4L2_CID_AUDIO_MUTE, 3, "RX mute cleanup") < 0)
            rc = -1;
        if (cad_route(cad, rx, ep.none, path, SND_MUTE_MUTED, SND_MUTE_MUTED,
                      "CAD FM mute cleanup") < 0)
            rc = -1;
    }
    if (audio >= 0) {
        if (query(audio, AUDIO_STOP, NULL) < 0) {
            report_error("msm_fm AUDIO_STOP");
            rc = -1;
        } else {
            puts("msm_fm AUDIO_STOP: OK");
        }
        if (close(audio) != 0) {
            report_error("msm_fm close");
            rc = -1;
        }
    }
    if (route_attempted &&
        cad_route(cad, ep.normal, ep.mic, CAD_DEVICE_PATH_RX_TX,
                  SND_MUTE_MUTED, SND_MUTE_MUTED, "CAD normal headset route muted") < 0)
        rc = -1;
    if (close(cad) != 0) {
        report_error("msm_cad close");
        rc = -1;
    }
    if (!rc && !interrupted)
        puts("FM listen sequence completed; audibility requires human confirmation.");
    return interrupted ? -1 : rc;
}

static int read_ps(int fd, unsigned char *data, size_t size)
{
    struct v4l2_buffer b;
    memset(&b, 0, sizeof(b));
    b.type = V4L2_BUF_TYPE_PRIVATE;
    b.memory = V4L2_MEMORY_USERPTR;
    b.index = TAV_PS_BUFFER;
    b.length = (uint32_t)size;
    b.m.userptr = (unsigned long)(uintptr_t)data;
    if (query(fd, VIDIOC_DQBUF, &b) < 0) {
        report_error("RDS PS DQBUF");
        return -1;
    }
    if (b.bytesused > size) {
        fputs("Invalid PS byte count.\n", stderr);
        return -1;
    }
    return (int)b.bytesused;
}

/* A received PS name is useful RF evidence; no PS within the deadline
 * is inconclusive (some stations omit RDS). Do not open CAD or msm_fm. */
static int test_rds(int fd)
{
    unsigned char data[128], first[13];
    size_t collected = 0, total = 0;
    int i, n;
    const struct timespec interval = {0, 250000000L};

    if (!headset_present() || interrupted) {
        fputs("RDS test requires connected wired headphones.\n", stderr);
        return -1;
    }
    /* Discard old buffered bytes before requesting fresh PS reception. */
    for (i = 0; i < 4; ++i) {
        if (interrupted)
            return -1;
        n = read_ps(fd, data, sizeof(data));
        if (n < 0)
            return -1;
        if (!n)
            break;
    }
    if (i == 4) {
        fputs("PS FIFO did not drain; cannot establish fresh reception.\n", stderr);
        return -1;
    }
    if (set_control(fd, TAV_RDSON, 1, "RDS receive enable") < 0)
        return -1;
    puts("RDS: listening for PS data for up to 12 seconds; receiver remains muted.");
    for (i = 0; i < 48; ++i) {
        size_t take;
        if (interrupted || !headset_present())
            return -1;
        if (nanosleep(&interval, NULL) != 0) {
            report_error("RDS wait");
            return -1;
        }
        n = read_ps(fd, data, sizeof(data));
        if (n < 0)
            return -1;
        total += (size_t)n;
        take = sizeof(first) - collected;
        if (take > (size_t)n)
            take = (size_t)n;
        memcpy(first + collected, data, take);
        collected += take;
        if (collected == sizeof(first)) {
            unsigned j;
            unsigned count = first[0] & 0x0f;
            printf("RDS PS bytes received=%zu; header=", total);
            for (j = 0; j < 5; ++j)
                printf("%02x ", first[j]);
            if (count >= 1 && count <= 12) {
                printf("candidate PS=\"");
                for (j = 5; j < sizeof(first); ++j)
                    putchar(first[j] >= 32 && first[j] <= 126 ? first[j] : '.');
                puts("\" (compare with known station)");
            } else {
                puts("unexpected PS header; not decoded");
            }
            return 0;
        }
    }
    printf("RDS PS bytes received=%zu; no complete PS sample, inconclusive.\n", total);
    return 0;
}

int main(int argc, char **argv)
{
    int fd;
    int rc = 0;
    int read_tuner = 0;
    int audio_test = 0;
    int rds_test = 0;
    unsigned volume = 1;
    enum listen_mode listen_test = 0;
    int rx_attempted = 0;
    unsigned khz = 0;
    struct v4l2_capability cap;
    struct v4l2_tuner tuner;
    struct sigaction sa;

    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc == 2 && strcmp(argv[1], "--tuner") == 0) {
        read_tuner = 1;
    } else if ((argc == 3 || argc == 4) &&
               (strcmp(argv[1], "--tune") == 0 ||
                strcmp(argv[1], "--rds-test") == 0 ||
                strcmp(argv[1], "--audio-test") == 0 ||
                strcmp(argv[1], "--listen-test") == 0 ||
                strcmp(argv[1], "--listen-soft") == 0 ||
                strcmp(argv[1], "--listen-caf") == 0 ||
                strcmp(argv[1], "--listen-analog") == 0 ||
                strcmp(argv[1], "--listen-analog-codec") == 0) &&
               parse_freq(argv[2], &khz) == 0) {
        audio_test = strcmp(argv[1], "--audio-test") == 0;
        rds_test = strcmp(argv[1], "--rds-test") == 0;
        if (!strcmp(argv[1], "--listen-test"))
            listen_test = LISTEN_BASELINE;
        else if (!strcmp(argv[1], "--listen-soft"))
            listen_test = LISTEN_SOFT;
        else if (!strcmp(argv[1], "--listen-caf"))
            listen_test = LISTEN_CAF;
        else if (!strcmp(argv[1], "--listen-analog"))
            listen_test = LISTEN_ANALOG;
        else if (!strcmp(argv[1], "--listen-analog-codec"))
            listen_test = LISTEN_ANALOG_CODEC;
        if (argc == 4) {
            if (!listen_test || strlen(argv[3]) != 1 ||
                argv[3][0] < '1' || argv[3][0] > '3') {
                fputs("Optional volume must be 1, 2 or 3 for listen tests only.\n", stderr);
                return 2;
            }
            volume = (unsigned)(argv[3][0] - '0');
        }
    } else if (argc != 1) {
        fprintf(stderr, "Usage: %s [--tuner | --tune <kHz> | --rds-test <kHz> | --audio-test <kHz> | --listen-* <kHz> [1|2|3]]\n"
                "CAF Brazil test band: 87500-107900, 200 kHz steps.\n", argv[0]);
        return 2;
    }

    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGINT, &sa, NULL) < 0 ||
        sigaction(SIGTERM, &sa, NULL) < 0 ||
        sigaction(SIGHUP, &sa, NULL) < 0) {
        report_error("sigaction");
        return 1;
    }

    if (listen_test && listen_preflight() < 0)
        return 1;

    printf("vee3 FM V6.3e: opening %s (receiver may power on)\n", device);
    fd = open(device, (khz ? O_RDWR : O_RDONLY) | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        report_error("open");
        return 1;
    }
    puts("open: OK");
    memset(&cap, 0, sizeof(cap));
    if (query(fd, VIDIOC_QUERYCAP, &cap) < 0) {
        report_error("VIDIOC_QUERYCAP");
        rc = 1;
        goto done;
    }
    printf("QUERYCAP: driver=%.16s card=%.32s bus=%.32s version=0x%08x caps=0x%08x\n",
           (const char *)cap.driver, (const char *)cap.card,
           (const char *)cap.bus_info, (unsigned)cap.version,
           (unsigned)cap.capabilities);
    if (!(cap.capabilities & V4L2_CAP_RADIO) ||
        !(cap.capabilities & V4L2_CAP_TUNER) ||
        strncmp((const char *)cap.driver, "radio-tavarua", sizeof(cap.driver))) {
        fputs("Expected Tavarua radio/tuner capabilities.\n", stderr);
        rc = 1;
        goto done;
    }

    if (interrupted) {
        rc = 1;
    } else if (khz) {
        if (tune_receiver(fd, khz, &rx_attempted) < 0)
            rc = 1;
        else if (audio_test && test_audio_session() < 0)
            rc = 1;
        else if (rds_test && test_rds(fd) < 0)
            rc = 1;
        else if (listen_test && test_listen(fd, listen_test, volume) < 0)
            rc = 1;
    } else if (read_tuner) {
        if (get_tuner(fd, &tuner) < 0) {
            rc = 1;
        } else {
            print_tuner(&tuner);
            puts("G_TUNER: raw values only; no station tuned.");
        }
    }

done:
    if (rx_attempted && set_control(fd, TAV_STATE, TAV_OFF, "RX off") < 0)
        rc = 1;
    if (close(fd) != 0) {
        report_error("close");
        rc = 1;
    } else {
        puts("close: OK");
    }
    if (interrupted)
        rc = 1;
    printf("RESULT: %s\n", rc == 0 ? "probe completed" : "probe failed");
    return rc;
}
