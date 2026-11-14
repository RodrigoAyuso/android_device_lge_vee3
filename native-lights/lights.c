/* SPDX-License-Identifier: Apache-2.0
 * Vee3 LP5521 Home RGB LED and existing LCD/button backlights.
 * Sysfs paths/command grammar follow the LG 3.4 Vee3 board and LP5521 driver.
 */
#define LOG_TAG "lights.vee3"
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <hardware/lights.h>
#include <log/log.h>

#ifndef VEE3_LED_BASE
#define VEE3_LED_BASE "/sys/class/leds"
#endif
#ifndef VEE3_BLINK_FILE
#define VEE3_BLINK_FILE "/sys/devices/platform/i2c-gpio.6/i2c-6/6-0032/led_blink"
#endif
#define LCD VEE3_LED_BASE "/lcd-backlight/brightness"
#define BUTTONS VEE3_LED_BASE "/button-backlight/brightness"
static const char* const rgb_paths[] = {
    VEE3_LED_BASE "/R/brightness", VEE3_LED_BASE "/G/brightness",
    VEE3_LED_BASE "/B/brightness"
};
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static struct light_state_t notification, battery, attention;

static int write_text(const char* path, const char* value) {
    int fd;
    do { fd = open(path, O_WRONLY | O_CLOEXEC); } while (fd < 0 && errno == EINTR);
    if (fd < 0) {
        const int err = errno;
        ALOGE("open %s: %s", path, strerror(err));
        return -err;
    }
    ssize_t bytes;
    do { bytes = write(fd, value, strlen(value)); } while (bytes < 0 && errno == EINTR);
    const int err = bytes < 0 ? errno : ((size_t)bytes == strlen(value) ? 0 : EIO);
    close(fd);
    if (err) ALOGE("write %s: %s", path, strerror(err));
    return -err;
}

static int write_number(const char* path, unsigned value) {
    char text[24];
    snprintf(text, sizeof(text), "%u\n", value);
    return write_text(path, text);
}

static unsigned brightness(const struct light_state_t* state) {
    return (77 * ((state->color >> 16) & 255) +
            150 * ((state->color >> 8) & 255) + 29 * (state->color & 255)) >> 8;
}

static unsigned max_brightness(const char* file, unsigned fallback) {
    FILE* input = fopen(file, "r");
    unsigned value = fallback;
    if (input) {
        if (fscanf(input, "%u", &value) != 1 || value == 0 || value > 65535) value = fallback;
        fclose(input);
    }
    return value;
}

static int set_backlight(struct light_device_t* device, const struct light_state_t* state) {
    (void)device;
    if (!state) return -EINVAL;
    pthread_mutex_lock(&lock);
    unsigned maximum = max_brightness(VEE3_LED_BASE "/lcd-backlight/max_brightness", 255);
    int rc = write_number(LCD, (brightness(state) * maximum + 127) / 255);
    pthread_mutex_unlock(&lock);
    return rc;
}

static int set_buttons(struct light_device_t* device, const struct light_state_t* state) {
    (void)device;
    if (!state) return -EINVAL;
    pthread_mutex_lock(&lock);
    /* The original Vee3 HAL uses 0..10, even if LED class reports 255. */
    const unsigned maximum = 10;
    int rc = write_number(BUTTONS, (brightness(state) * maximum + 254) / 255);
    pthread_mutex_unlock(&lock);
    return rc;
}

static int lit(const struct light_state_t* state) { return (state->color & 0xffffff) != 0; }

static int apply_rgb_locked(void) {
    const struct light_state_t* state = lit(&attention) ? &attention :
        (lit(&notification) ? &notification : &battery);
    const unsigned color = state->color & 0xffffff;
    if (color && state->flashMode == LIGHT_FLASH_TIMED &&
            state->flashOnMS > 0 && state->flashOffMS > 0) {
        char pattern[64];
        snprintf(pattern, sizeof(pattern), "0x%06x %d %d\n", color,
                 state->flashOnMS, state->flashOffMS);
        return write_text(VEE3_BLINK_FILE, pattern);
    }
    /* Stop hardware engines before manual PWM. Never pass NULL to %s. */
    int rc = write_text(VEE3_BLINK_FILE, "0x000000 0 0\n");
    if (rc) return rc;
    for (unsigned i = 0; i < 3; ++i) {
        int error = write_number(rgb_paths[i], (color >> (16 - 8 * i)) & 255);
        if (!rc) rc = error;
    }
    return rc;
}

static int set_rgb(struct light_state_t* saved, const struct light_state_t* state) {
    if (!state) return -EINVAL;
    pthread_mutex_lock(&lock);
    *saved = *state;
    int rc = apply_rgb_locked();
    pthread_mutex_unlock(&lock);
    return rc;
}
static int set_notification(struct light_device_t* device, const struct light_state_t* state) {
    (void)device; return set_rgb(&notification, state);
}
static int set_battery(struct light_device_t* device, const struct light_state_t* state) {
    (void)device; return set_rgb(&battery, state);
}
static int set_attention(struct light_device_t* device, const struct light_state_t* state) {
    (void)device; return set_rgb(&attention, state);
}
static int close_light(struct hw_device_t* device) { free(device); return 0; }

static int open_light(const struct hw_module_t* module, const char* name, struct hw_device_t** out) {
    if (!module || !name || !out) return -EINVAL;
    *out = NULL;
    int (*setter)(struct light_device_t*, const struct light_state_t*) = NULL;
    if (!strcmp(name, LIGHT_ID_BACKLIGHT)) {
        if (access(LCD, F_OK)) return -errno;
        setter = set_backlight;
    } else if (!strcmp(name, LIGHT_ID_BUTTONS)) {
        if (access(BUTTONS, F_OK)) return -errno;
        setter = set_buttons;
    } else {
        if (!strcmp(name, LIGHT_ID_NOTIFICATIONS)) setter = set_notification;
        else if (!strcmp(name, LIGHT_ID_BATTERY)) setter = set_battery;
        else if (!strcmp(name, LIGHT_ID_ATTENTION)) setter = set_attention;
        else return -EINVAL;
        for (unsigned i = 0; i < 3; ++i) if (access(rgb_paths[i], F_OK)) return -errno;
        if (access(VEE3_BLINK_FILE, F_OK)) return -errno;
    }
    struct light_device_t* device = calloc(1, sizeof(*device));
    if (!device) return -ENOMEM;
    device->common.tag = HARDWARE_DEVICE_TAG;
    device->common.version = LIGHTS_DEVICE_API_VERSION_1_0;
    device->common.module = (struct hw_module_t*)module;
    device->common.close = close_light;
    device->set_light = setter;
    *out = &device->common;
    return 0;
}
static struct hw_module_methods_t methods = { .open = open_light };
struct hw_module_t HAL_MODULE_INFO_SYM = {
    .tag = HARDWARE_MODULE_TAG,
    .module_api_version = HARDWARE_MODULE_API_VERSION(1, 0),
    .hal_api_version = HARDWARE_HAL_API_VERSION,
    .id = LIGHTS_HARDWARE_MODULE_ID,
    .name = "Vee3 LP5521 RGB and backlight",
    .author = "LG Vee3 port",
    .methods = &methods,
};
