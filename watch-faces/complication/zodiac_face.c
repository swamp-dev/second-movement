/*
 * MIT License
 *
 * Copyright (c) 2025 second-movement contributors
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "zodiac_face.h"
#include "watch.h"
#include "watch_utility.h"
#include "sunriset.h"

// Signs come from the Sun's ecliptic longitude, from sunpos() in
// lib/sunriset. It is a low-precision model: ingress times come out within
// about 15 minutes, so an ingress that close to local midnight can show the
// neighbouring date.

typedef struct {
    const char *name;          // 5 characters, for the custom LCD
    const char *abbreviation;  // 2 characters, for the classic LCD
} zodiac_sign_t;

#define ZODIAC_SIGN_COUNT 12

// In zodiac order, Aquarius (ecliptic longitude 300-330 degrees) first.
static const zodiac_sign_t zodiac_signs[ZODIAC_SIGN_COUNT] = {
    {"Aquar", "AQ"},
    {"Pisce", "PI"},
    {"Aries", "AR"},
    {"Tauru", "TA"},
    {"Gemin", "GE"},
    {"Cance", "CN"},
    {"Leo  ", "LE"},
    {"Virgo", "VI"},
    {"Libra", "LI"},
    {"Scorp", "SC"},
    {"Sagit", "SA"},
    {"Capri", "CR"},
};

#define SECONDS_PER_DAY 86400
// 2000 Jan 0.0 UT (1999-12-31 00:00), the epoch of sunpos().
#define SUNRISET_EPOCH 946598400
// The Sun's mean motion along the ecliptic, degrees per day.
#define SUN_DEGREES_PER_DAY 0.9856474

// Month and day of a Unix time on or after 1970 (Hinnant's civil_from_days).
static void _civil_date(int64_t t, uint8_t *month, uint8_t *day) {
    int64_t z = t / SECONDS_PER_DAY + 719468;
    int64_t era = z / 146097;
    int64_t doe = z - era * 146097;                                        // day of era
    int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;   // year of era
    int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);                 // day of year, from 1 March
    int64_t mp = (5 * doy + 2) / 153;                                      // month, from March
    *day = (uint8_t)(doy - (153 * mp + 2) / 5 + 1);
    *month = (uint8_t)(mp < 10 ? mp + 3 : mp - 9);
}

static double _sun_longitude(double days) {
    double lon, r;
    sunpos(days, &lon, &r);
    return lon;
}

// Index into zodiac_signs[] of the sign the Sun is in at `now` (Unix time,
// UTC). Aries starts at 0 degrees and is third in zodiac_signs[].
static uint8_t _zodiac_sign_at(int64_t now) {
    double days = (double)(now - SUNRISET_EPOCH) / SECONDS_PER_DAY;
    uint8_t thirty = (uint8_t)(_sun_longitude(days) / 30.0) % ZODIAC_SIGN_COUNT;
    return (thirty + 2) % ZODIAC_SIGN_COUNT;
}

// Local month (1-12) and day (1-31) on which the Sun enters `sign`, for the
// entry nearest to `now` (Unix time, UTC): the current sign's start, a coming
// sign's next start, or a recent sign's last one. For the sign opposite the
// Sun, half a year either way, which entry is nearest flips around that day.
// `utc_offset` (seconds) is today's, so in a zone that changes daylight saving
// before or after the ingress, an ingress within an hour of local midnight
// can show the neighbouring date.
static void _zodiac_sign_start_date(uint8_t sign, int64_t now, int32_t utc_offset,
                                    uint8_t *month, uint8_t *day) {
    double target = ((sign + 10) % ZODIAC_SIGN_COUNT) * 30.0;
    double days = (double)(now - SUNRISET_EPOCH) / SECONDS_PER_DAY;
    // Newton steps on the longitude, wrapped to -180..180 so they head for the
    // nearest entry. The Sun's speed varies by 3%, so four steps land within
    // seconds.
    for (int i = 0; i < 4; i++) {
        days += rev180(target - _sun_longitude(days)) / SUN_DEGREES_PER_DAY;
    }

    _civil_date(SUNRISET_EPOCH + (int64_t)floor(days * SECONDS_PER_DAY) + utc_offset, month, day);
}

void zodiac_face_setup(uint8_t watch_face_index, void **context_ptr) {
    (void)watch_face_index;

    if (*context_ptr == NULL) {
        *context_ptr = malloc(sizeof(zodiac_face_state_t));
        if (*context_ptr == NULL) return;
        memset(*context_ptr, 0, sizeof(zodiac_face_state_t));
    }
}

static void _zodiac_face_display(zodiac_face_state_t *state) {
    // Display the sign and the local date the Sun enters it, nearest to now
    const char *current_sign = zodiac_signs[state->current_sign_index].name;
    uint8_t start_month, start_day;
    _zodiac_sign_start_date(state->current_sign_index, (int64_t)movement_get_utc_timestamp(),
                            movement_get_current_timezone_offset(), &start_month, &start_day);

    char bottom[9];
    snprintf(bottom, sizeof(bottom), "%02u%02uSt", start_month, start_day);

    watch_display_text_with_fallback(WATCH_POSITION_TOP, current_sign, zodiac_signs[state->current_sign_index].abbreviation);
    watch_display_text(WATCH_POSITION_BOTTOM, bottom);
}

void zodiac_face_activate(void *context) {
    if (watch_sleep_animation_is_running()) watch_stop_sleep_animation();

    zodiac_face_state_t *state = (zodiac_face_state_t *)context;
    if (state == NULL) // setup's malloc failed; the loop shows the error
        return;

    // Setup runs once at boot, before the clock is set, so the sign must be
    // recomputed here or the face would show the boot-time sign forever.
    state->current_sign_index = _zodiac_sign_at((int64_t)movement_get_utc_timestamp());
}

bool zodiac_face_loop(movement_event_t event, void *context) {
    zodiac_face_state_t *state = (zodiac_face_state_t *)context;

    // setup's malloc failed: show it, but let MODE still leave the face
    if (state == NULL) {
        watch_display_text_with_fallback(WATCH_POSITION_TOP, "Zodia", "ZC");
        watch_display_text(WATCH_POSITION_BOTTOM, "Error");
        return movement_default_loop_handler(event);
    }

    switch (event.event_type) {
        case EVENT_ACTIVATE:
            _zodiac_face_display(state);
            break;

        case EVENT_ALARM_BUTTON_UP:
            // Move to the next zodiac sign
            state->current_sign_index = (state->current_sign_index + 1) % ZODIAC_SIGN_COUNT;
            _zodiac_face_display(state);
            break;

        case EVENT_LOW_ENERGY_UPDATE:
            if (!watch_sleep_animation_is_running())
                watch_start_sleep_animation(1000);
            break;

        case EVENT_LIGHT_BUTTON_UP:
            // Move to the previous zodiac sign
            if (state->current_sign_index == 0) {
                state->current_sign_index = ZODIAC_SIGN_COUNT - 1;
            } else {
                state->current_sign_index--;
            }
            _zodiac_face_display(state);
            break;

        case EVENT_LIGHT_LONG_PRESS:
            movement_illuminate_led();
            break;

        case EVENT_TIMEOUT:
            movement_move_to_face(0);
            break;

        case EVENT_ALARM_BUTTON_DOWN:
        case EVENT_ALARM_LONG_PRESS:
        case EVENT_LIGHT_BUTTON_DOWN:
            break;

        default:
            return movement_default_loop_handler(event);
    }

    return true;
}

void zodiac_face_resign(void *context) {
    (void)context;
}
