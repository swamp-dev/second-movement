// zodiac_face (watch-faces/complication/zodiac_face.c) on the face harness,
// on both LCD types: the sign the Sun is in, the local date it entered, and
// browsing the signs with ALARM and LIGHT.

#define _POSIX_C_SOURCE 200809L  // gmtime_r
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "check.h"
#include "harness.h"
#include "watch_utility.h"
#include "zones.h"
#include "complication/zodiac_face.h"

enum { AQUARIUS, PISCES, ARIES, TAURUS, GEMINI, CANCER, LEO, VIRGO, LIBRA, SCORPIO, SAGITTARIUS, CAPRICORN, SIGN_COUNT };

// What the face shows on top: the name on custom, the abbreviation on classic.
static const struct {
    const char *name;
    const char *abbreviation;
} signs[SIGN_COUNT] = {
    {"Aquar", "AQ"}, {"Pisce", "PI"}, {"Aries", "AR"}, {"Tauru", "TA"},
    {"Gemin", "GE"}, {"Cance", "CN"}, {"Leo  ", "LE"}, {"Virgo", "VI"},
    {"Libra", "LI"}, {"Scorp", "SC"}, {"Sagit", "SA"}, {"Capri", "CR"},
};

#define MINUTE 60
#define HOUR (60 * MINUTE)
#define DAY (24 * HOUR)

static watch_lcd_type_t lcd;

// Unix time of a UTC date and time, for 1970 to 2099 (days_from_civil).
static int64_t utc(int y, int m, int d, int hh, int mm) {
    y -= m <= 2;
    int era = y / 400, yoe = y - era * 400;
    int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    int64_t days = (int64_t)era * 146097 + doe - 719468;
    return days * DAY + hh * HOUR + mm * MINUTE;
}

static void start_face(int64_t now, uint8_t zone) {
    movement_settings_t settings = harness_default_settings();
    settings.bit.time_zone = zone;
    harness_init(lcd, watch_utility_date_time_from_unix_time((uint32_t)now, 0), settings);
    harness_load_face(&zodiac_face);
}

static const char *top_of(uint8_t sign) {
    return lcd == WATCH_LCD_TYPE_CUSTOM ? signs[sign].name : signs[sign].abbreviation;
}

// The sign on top, or -1 if none matches.
static int shown_sign(void) {
    for (uint8_t i = 0; i < SIGN_COUNT; i++) {
        if (fake_lcd_shows(WATCH_POSITION_TOP, top_of(i))) return i;
    }
    return -1;
}

// The sign on top, and "MMDDSt" at the bottom.
static void check_screen(uint8_t sign, uint8_t month, uint8_t day, const char *what) {
    char bottom[16];
    snprintf(bottom, sizeof(bottom), "%02u%02uSt", month, day);
    int failures = check_failures;
    CHECK(fake_lcd_shows(WATCH_POSITION_TOP, top_of(sign)));
    CHECK(fake_lcd_shows(WATCH_POSITION_BOTTOM, bottom));
    if (check_failures != failures) {
        fprintf(stderr, "(the failures above: %s, %s LCD, expected %s %s)\n", what,
                lcd == WATCH_LCD_TYPE_CUSTOM ? "custom" : "classic", top_of(sign), bottom);
    }
}

// Published equinox and solstice times (UTC), where the Sun enters Aries,
// Cancer, Libra and Capricorn. The face's solar model leaves out nutation and
// aberration, and for these six it puts the ingress 1 to 14 minutes off (13.2
// for March 2026), so check the sign 20 minutes either side.
static void test_sign_flips_at_equinoxes_and_solstices(void) {
    const struct {
        int64_t at;
        uint8_t sign_before, sign_after;
    } ingresses[] = {
        {utc(2026, 3, 20, 14, 46), PISCES, ARIES},
        {utc(2026, 6, 21, 8, 24), GEMINI, CANCER},
        {utc(2026, 9, 23, 0, 5), VIRGO, LIBRA},
        {utc(2026, 12, 21, 20, 50), SAGITTARIUS, CAPRICORN},
        {utc(2028, 3, 20, 2, 17), PISCES, ARIES},
        {utc(2028, 6, 20, 20, 2), GEMINI, CANCER},
    };
    for (size_t i = 0; i < sizeof(ingresses) / sizeof(ingresses[0]); i++) {
        start_face(ingresses[i].at - 20 * MINUTE, UTZ_UTC);
        CHECK_EQ_INT(shown_sign(), ingresses[i].sign_before, "ingress %zu, before", i);
        start_face(ingresses[i].at + 20 * MINUTE, UTZ_UTC);
        CHECK_EQ_INT(shown_sign(), ingresses[i].sign_after, "ingress %zu, after", i);
    }
}

// The start date is the local date of the ingress, so it depends on the time zone.
static void test_start_date_is_local(void) {
    int64_t april_2026 = utc(2026, 4, 1, 16, 0);
    start_face(april_2026, UTZ_NEW_YORK);
    check_screen(ARIES, 3, 20, "Aries 2026, New York");
    // 2028-03-20 02:17 UTC is still 19 March in New York.
    int64_t april_2028 = utc(2028, 4, 1, 16, 0);
    start_face(april_2028, UTZ_NEW_YORK);
    check_screen(ARIES, 3, 19, "Aries 2028, New York");
    start_face(april_2028, UTZ_UTC);
    check_screen(ARIES, 3, 20, "Aries 2028, UTC");
    // 2026-09-23 00:05 UTC is 22 September in New York.
    int64_t october_2026 = utc(2026, 10, 1, 16, 0);
    start_face(october_2026, UTZ_NEW_YORK);
    check_screen(LIBRA, 9, 22, "Libra 2026, New York");
    start_face(october_2026, UTZ_UTC);
    check_screen(LIBRA, 9, 23, "Libra 2026, UTC");
    start_face(utc(2028, 7, 1, 16, 0), UTZ_NEW_YORK);
    check_screen(CANCER, 6, 20, "Cancer 2028, New York");
    // East of UTC the local date can be a day later: 2026-12-21 20:50 UTC is
    // 22 December in Auckland (+13 in summer) and Tokyo (+9).
    int64_t january_2027 = utc(2027, 1, 5, 0, 0);
    start_face(january_2027, UTZ_AUCKLAND);
    check_screen(CAPRICORN, 12, 22, "Capricorn 2026, Auckland");
    start_face(january_2027, UTZ_TOKYO);
    check_screen(CAPRICORN, 12, 22, "Capricorn 2026, Tokyo");
    start_face(january_2027, UTZ_UTC);
    check_screen(CAPRICORN, 12, 21, "Capricorn 2026, UTC");
}

// ALARM steps to the next sign and LIGHT to the one before, wrapping around.
// A browsed sign shows its ingress nearest to now: past for the signs just
// gone, future for the ones coming.
static void test_browse_signs(void) {
    start_face(utc(2026, 11, 11, 17, 0), UTZ_NEW_YORK);
    check_screen(SCORPIO, 10, 23, "Scorpio, now");
    harness_press(BUTTON_ALARM, PRESS_SHORT);
    harness_press(BUTTON_ALARM, PRESS_SHORT);
    check_screen(CAPRICORN, 12, 21, "Capricorn, next month");
    harness_press(BUTTON_ALARM, PRESS_SHORT);
    harness_press(BUTTON_ALARM, PRESS_SHORT);
    harness_press(BUTTON_ALARM, PRESS_SHORT);
    check_screen(ARIES, 3, 20, "Aries, next March");
    for (int i = 0; i < 9; i++) harness_press(BUTTON_LIGHT, PRESS_SHORT);
    check_screen(CANCER, 6, 21, "Cancer, last June");
    // Around the end of the table both ways: Capricorn to Aquarius and back.
    start_face(utc(2027, 1, 5, 12, 0), UTZ_UTC);
    check_screen(CAPRICORN, 12, 21, "Capricorn, now");
    harness_press(BUTTON_ALARM, PRESS_SHORT);
    CHECK_EQ_INT(shown_sign(), AQUARIUS, "ALARM after Capricorn");
    harness_press(BUTTON_LIGHT, PRESS_SHORT);
    CHECK_EQ_INT(shown_sign(), CAPRICORN, "LIGHT after Aquarius");
}

// Every sign reads differently on top, including the classic LCD's two
// characters (Cancer and Capricorn once collided there).
static void test_signs_are_distinct_on_screen(void) {
    start_face(utc(2026, 1, 25, 12, 0), UTZ_UTC);
    char seen[SIGN_COUNT][16];
    for (uint8_t i = 0; i < SIGN_COUNT; i++) {
        CHECK_EQ_INT(shown_sign(), i, "browsing, step %u", i);
        fake_lcd_text(WATCH_POSITION_TOP, seen[i], sizeof(seen[i]));
        for (uint8_t j = 0; j < i; j++) {
            CHECK(strcmp(seen[i], seen[j]) != 0);
        }
        harness_press(BUTTON_ALARM, PRESS_SHORT);
    }
}

// Local month and day at Unix time t, from the host C library, so the daily
// walk checks the face's own date conversion independently.
static void local_date(int64_t t, int32_t utc_offset, uint8_t *month, uint8_t *day) {
    time_t local = (time_t)(t + utc_offset);
    struct tm tm;
    gmtime_r(&local, &tm);
    *month = (uint8_t)(tm.tm_mon + 1);
    *day = (uint8_t)tm.tm_mday;
}

// The start date at the bottom.
static void shown_date(uint8_t *month, uint8_t *day) {
    char bottom[16];
    fake_lcd_text(WATCH_POSITION_BOTTOM, bottom, sizeof(bottom));
    unsigned m = 0, d = 0;
    CHECK(sscanf(bottom, "%2u%2u", &m, &d) == 2);
    *month = (uint8_t)m;
    *day = (uint8_t)d;
}

// Walking 2026-2030 a day at a time, at noon UTC, re-entering the face each
// day: the sign stays or moves to the next one, each sign's start date stays
// put while it lasts, and that date is the day of the change or the day before
// (the ingress fell between two samples). UTC has no daylight saving, which
// would move an ingress near midnight to the neighbouring date.
static void test_five_years_daily(void) {
    int64_t t = utc(2026, 1, 1, 12, 0);
    start_face(t, UTZ_UTC);
    int last = shown_sign();
    uint8_t last_m = 0, last_d = 0;
    shown_date(&last_m, &last_d);
    unsigned changes = 0;
    for (int i = 1; i < 5 * 365; i++) {
        t += DAY;
        harness_set_time(watch_utility_date_time_from_unix_time((uint32_t)t, 0));
        harness_press(BUTTON_MODE, PRESS_SHORT);  // to the home face
        harness_press(BUTTON_MODE, PRESS_SHORT);  // and back, which activates the face
        harness_buzzer_clear();                   // the button beeps would fill the log
        int s = shown_sign();
        uint8_t m = 0, d = 0;
        shown_date(&m, &d);
        CHECK(s >= 0);
        CHECK(s == last || s == (last + 1) % SIGN_COUNT);
        if (s == last) {
            CHECK(m == last_m && d == last_d);
        } else {
            changes++;
            int32_t offset = movement_get_current_timezone_offset();
            uint8_t today_m = 0, today_d = 0, yday_m = 0, yday_d = 0;
            local_date(t, offset, &today_m, &today_d);
            local_date(t - DAY, offset, &yday_m, &yday_d);
            CHECK((m == today_m && d == today_d) || (m == yday_m && d == yday_d));
        }
        last = s; last_m = m; last_d = d;
    }
    // 1 Jan 2026 to 30 Dec 2030: every sign starts once a year, Capricorn on ~21 Dec.
    CHECK_EQ_INT(changes, 5 * 12, "sign changes in 5 years");
}

int main(void) {
    const watch_lcd_type_t types[] = {WATCH_LCD_TYPE_CLASSIC, WATCH_LCD_TYPE_CUSTOM};
    for (size_t i = 0; i < sizeof(types) / sizeof(types[0]); i++) {
        lcd = types[i];
        test_sign_flips_at_equinoxes_and_solstices();
        test_start_date_is_local();
        test_browse_signs();
        test_signs_are_distinct_on_screen();
        test_five_years_daily();
    }
    return check_summary("test_face_zodiac");
}
