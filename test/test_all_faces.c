// Smoke test over every watch face: each one runs on the face harness, on
// both LCD types, through a long seeded random run of button presses, ticks,
// time passing, time jumps (across year ends and DST changes), timeouts,
// low-energy mode and resign/activate cycles. It checks only that nothing
// trips AddressSanitizer or UBSan, the harness doesn't abort, and every
// display position reads as a character or a blank.
//
// The face list is build/all_faces.h, which test/Makefile generates from
// watch-faces.mk, so a new face is in it with no edit here. all_faces_skip.h
// says what is left out and why.
//
// A failure prints the face, LCD, seed and step, and the command that replays
// it: ALL_FACES_ONLY=<face> build/test_all_faces, which runs that face alone,
// classic then custom, and keeps its printf output. ALL_FACES_LCD=<classic|
// custom> runs one LCD only, but a face's statics carry over from the classic
// run, so a custom failure may not reproduce that way. ALL_FACES_SEED changes
// the seed of every run, and ALL_FACES_STEPS the number of steps in each.

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>

#include <sanitizer/common_interface_defs.h>

#include "check.h"
#include "harness.h"
#include "watch_utility.h"
#include "zones.h"
#include "all_faces.h"

// From <unistd.h>, which can't be included here: its sleep() clashes with
// watch_deepsleep.h's.
int dup(int fd);
int dup2(int fd, int fd2);
int close(int fd);
#define STDOUT_FILENO 1

#define DEFAULT_STEPS 5000

typedef struct {
    const char *name;
    watch_face_t face;
} face_entry_t;

#define FACE_ENTRY(f) {#f, f},
static const face_entry_t faces[] = {ALL_FACES(FACE_ENTRY)};
#define NUM_FACES (sizeof(faces) / sizeof(faces[0]))

typedef enum { SKIP_NONE, SKIP_RUN_ENTRY, SKIP_GLYPHS_ENTRY } skip_kind_t;

typedef struct {
    const char *name;
    skip_kind_t kind;
    const char *reason;
} skip_entry_t;

#define SKIP_BUILD(f, reason)
#define SKIP_RUN(f, reason) {#f, SKIP_RUN_ENTRY, reason},
#define SKIP_GLYPHS(f, reason) {#f, SKIP_GLYPHS_ENTRY, reason},
static const skip_entry_t skips[] = {
#include "all_faces_skip.h"
    {NULL, SKIP_NONE, NULL},
};

static skip_kind_t skip_kind(const char *name) {
    for (size_t i = 0; skips[i].name; i++) {
        if (strcmp(skips[i].name, name) == 0) return skips[i].kind;
    }
    return SKIP_NONE;
}

// Every SKIP_RUN and SKIP_GLYPHS entry names a face in the list, so an entry
// for a renamed or removed face doesn't linger.
static bool skips_name_faces(void) {
    bool ok = true;
    for (size_t i = 0; skips[i].name; i++) {
        bool found = false;
        for (size_t f = 0; f < NUM_FACES && !found; f++) found = strcmp(skips[i].name, faces[f].name) == 0;
        if (!found) {
            fprintf(stderr, "test_all_faces: all_faces_skip.h names %s, which isn't in watch-faces.mk\n", skips[i].name);
            ok = false;
        }
    }
    return ok;
}

// What is running, for the failure report.
static const char *current_face;
static const char *current_lcd;
static uint32_t current_seed;
static int current_step = -1;

// Faces keep static state across harness_init, so the replay runs the whole
// face again, classic then custom, rather than only the run that failed.
static const char *seed_env;

static void print_replay(void) {
    if (!current_face) return;
    fprintf(stderr, "test_all_faces: failed in %s on %s (seed %u) at step %d. Replay with:\n"
                    "  ALL_FACES_ONLY=%s%s%s build/test_all_faces\n",
            current_face, current_lcd, current_seed, current_step, current_face,
            seed_env ? " ALL_FACES_SEED=" : "", seed_env ? seed_env : "");
}

// UBSan exits without running the death callback, but calls this hook (a
// weak symbol in its runtime) for each report.
void __ubsan_on_report(void);
void __ubsan_on_report(void) {
    print_replay();
}

static void on_abort(int sig) {
    print_replay();
    signal(sig, SIG_DFL);
    raise(sig);
}

// xorshift32: the test's own generator, so a face calling rand() can't shift
// the event sequence.
static uint32_t rng_state;

static uint32_t rng(void) {
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

static uint32_t rng_range(uint32_t lo, uint32_t hi) {
    return lo + rng() % (hi - lo + 1);
}

static uint32_t name_hash(const char *s) {
    uint32_t h = 2166136261u;
    while (*s) h = (h ^ (uint8_t)*s++) * 16777619u;
    return h;
}

static watch_date_time_t date_time(uint16_t year, uint8_t month, uint8_t day, uint8_t hour, uint8_t minute, uint8_t second) {
    watch_date_time_t dt = {0};
    dt.unit.year = year - WATCH_RTC_REFERENCE_YEAR;
    dt.unit.month = month;
    dt.unit.day = day;
    dt.unit.hour = hour;
    dt.unit.minute = minute;
    dt.unit.second = second;
    return dt;
}

// The RTC holds 2020..2083; stay inside it with room for a run's worth of
// jumps forward.
#define FIRST_YEAR 2021
#define LAST_YEAR 2080

static uint32_t now_unix(void) {
    return watch_utility_date_time_to_unix_time(harness_utc_date_time(), 0);
}

static void jump_to(uint32_t unix_time) {
    harness_set_time(watch_utility_date_time_from_unix_time(unix_time, 0));
}

// A time jump, as setting the clock or a long absence does.
static void time_jump(void) {
    uint16_t year = rng_range(FIRST_YEAR, LAST_YEAR);
    switch (rng() % 4) {
        case 0:  // just before the new year in some zone: UTC-12..UTC+14
            jump_to(watch_utility_convert_to_unix_time(year, 12, 31, 23, 59, 50, (int32_t)rng_range(0, 26) * 3600 - 12 * 3600));
            break;
        case 1: {  // just before an hour turns, in the months DST changes
            static const uint8_t months[] = {3, 4, 9, 10, 11};
            harness_set_time(date_time(year, months[rng() % 5], rng_range(1, 28), rng_range(0, 23), 59, 50));
            break;
        }
        case 2: {  // days to a year ahead
            uint32_t later = now_unix() + rng_range(1, 400) * 86400u + rng_range(0, 86399);
            if (later < watch_utility_convert_to_unix_time(LAST_YEAR + 1, 1, 1, 0, 0, 0, 0)) jump_to(later);
            break;
        }
        default:  // anywhere
            harness_set_time(date_time(year, rng_range(1, 12), rng_range(1, 28), rng_range(0, 23), rng_range(0, 59), rng_range(0, 59)));
            break;
    }
}

// Lets time pass in pieces of at most a minute, clearing the buzzer log
// between them: a face beeping every second would fill it over a long wait.
static void wait(uint32_t seconds) {
    while (seconds) {
        uint32_t piece = seconds < 60 ? seconds : 60;
        harness_advance(piece);
        harness_buzzer_clear();
        seconds -= piece;
    }
}

static harness_button_t random_button(void) {
    return (harness_button_t)(rng() % 3);
}

static void step(void) {
    // Back to the face under test after it left (a MODE press, a timeout,
    // movement_move_to_face(0)): its resign and activate both run again.
    if (harness_current_face() != HARNESS_FACE_INDEX && !harness_is_sleeping()) {
        harness_press(BUTTON_MODE, PRESS_SHORT);
        return;
    }
    // Weights in thousandths. Time costs 128 harness steps a second, so the
    // long waits (the resign timeout, low-energy mode) are rare.
    uint32_t r = rng() % 1000;
    if (harness_is_sleeping()) {
        // In low-energy mode only ALARM wakes the watch, and there are no ticks.
        if (r < 500) harness_press(BUTTON_ALARM, PRESS_SHORT);
        else if (r < 900) wait(rng_range(1, 60));
        else time_jump();
    } else if (r < 350) {
        harness_press(random_button(), PRESS_SHORT);
    } else if (r < 450) {
        harness_press(random_button(), PRESS_LONG);
    } else if (r < 800) {
        // A few seconds of ticks, at whatever frequency the face asked for.
        // (harness_tick would abort if low-energy mode began meanwhile.)
        wait(rng_range(1, 3));
    } else if (r < 930) {
        wait(rng_range(4, 30));
    } else if (r < 955) {
        wait(rng_range(61, 90));  // past the 60 s resign timeout
    } else if (r < 995) {
        time_jump();
    } else {
        wait(rng_range(601, 660));  // into low-energy mode after 600 s
    }
}

// Every display position reads as a character or a blank.
static void check_glyphs(void) {
    for (uint8_t p = 0; p < fake_lcd_num_positions(); p++) {
        if (!fake_lcd_decodes(p)) {
            char full[16];
            CHECK_EQ_INT(fake_lcd_decodes(p), true, "%s on %s, seed %u, step %d: position %d is not a character (display \"%s\")",
                         current_face, current_lcd, current_seed, current_step, p,
                         fake_lcd_text(WATCH_POSITION_FULL, full, sizeof(full)));
            print_replay();
            return;
        }
    }
}

static void run_face(const face_entry_t *entry, watch_lcd_type_t lcd, uint32_t seed, int steps) {
    current_face = entry->name;
    current_lcd = lcd == WATCH_LCD_TYPE_CUSTOM ? "custom" : "classic";
    current_seed = seed;
    current_step = -1;
    rng_state = seed ? seed : 1;
    srand(seed);

    movement_settings_t settings = harness_default_settings();
    settings.bit.time_zone = rng() % NUM_ZONE_NAMES;
    settings.bit.clock_mode_24h = rng() % 2;
    settings.bit.le_interval = 1;  // low-energy mode after 10 minutes, the shortest setting
    settings.bit.to_interval = 0;  // back to the first face after 60 s
    harness_init(lcd, date_time(rng_range(FIRST_YEAR, LAST_YEAR), rng_range(1, 12), rng_range(1, 28),
                                rng_range(0, 23), rng_range(0, 59), rng_range(0, 59)), settings);
    harness_load_face(&entry->face);

    bool glyphs = skip_kind(entry->name) != SKIP_GLYPHS_ENTRY;
    int failures = check_failures;
    for (current_step = 0; current_step < steps; current_step++) {
        harness_buzzer_clear();  // the log holds 256 sounds; chimes and beeps would fill it
        step();
        if (glyphs) check_glyphs();
        if (check_failures > failures) break;  // one report per run
    }
    current_face = NULL;
}

int main(void) {
    signal(SIGABRT, on_abort);
    __sanitizer_set_death_callback(print_replay);

    const char *only = getenv("ALL_FACES_ONLY");
    const char *lcd_name = getenv("ALL_FACES_LCD");
    seed_env = getenv("ALL_FACES_SEED");
    const char *steps_env = getenv("ALL_FACES_STEPS");
    int steps = steps_env ? atoi(steps_env) : DEFAULT_STEPS;
    if (steps <= 0 || (lcd_name && strcmp(lcd_name, "classic") != 0 && strcmp(lcd_name, "custom") != 0)) {
        fprintf(stderr, "test_all_faces: ALL_FACES_STEPS must be a positive number and ALL_FACES_LCD classic or custom\n");
        return 1;
    }
    if (!skips_name_faces()) return 1;

    // Faces printf debug output (lis2dw_monitor_face prints every reading):
    // thousands of lines, some binary. It goes to /dev/null unless one face is
    // being replayed.
    int saved_stdout = -1;
    if (!only) {
        fflush(stdout);
        saved_stdout = dup(STDOUT_FILENO);
        int devnull = open("/dev/null", O_WRONLY);
        if (saved_stdout < 0 || devnull < 0 || dup2(devnull, STDOUT_FILENO) < 0) {
            perror("test_all_faces: silencing the faces' output");
            return 1;
        }
        close(devnull);
    }

    int ran = 0, skipped = 0;
    for (size_t i = 0; i < NUM_FACES; i++) {
        if (only && strcmp(only, faces[i].name) != 0) continue;
        if (!only && skip_kind(faces[i].name) == SKIP_RUN_ENTRY) {
            skipped++;
            continue;
        }
        for (int l = 0; l < 2; l++) {
            watch_lcd_type_t lcd = l ? WATCH_LCD_TYPE_CUSTOM : WATCH_LCD_TYPE_CLASSIC;
            if (lcd_name && strcmp(lcd_name, l ? "custom" : "classic") != 0) continue;
            uint32_t seed = seed_env ? (uint32_t)strtoul(seed_env, NULL, 0) : name_hash(faces[i].name) ^ (uint32_t)l;
            run_face(&faces[i], lcd, seed, steps);
        }
        ran++;
    }
    if (only && ran == 0) {
        fprintf(stderr, "test_all_faces: no face named %s in build/all_faces.h\n", only);
        return 1;
    }
    if (saved_stdout >= 0) {
        fflush(stdout);
        dup2(saved_stdout, STDOUT_FILENO);
        close(saved_stdout);
    }
    printf("test_all_faces: %d faces, %d steps each on both LCDs, %d skipped (all_faces_skip.h)\n", ran, steps, skipped);
    return check_summary("test_all_faces");
}
