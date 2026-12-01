# Host-side unit tests: plain C, built with the PC's compiler, with no ARM
# toolchain and no hardware headers. Run from the repo root: make -C test

# CC is make's default (cc) unless the environment sets it (the nix shell sets gcc).
CFLAGS := -std=c11 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all
CPPFLAGS := -I. -I../lib/zodiac -I../lib/planetary -I../lib/sunriset -I../lib/sun_events -I../lib/pet -I../lib/zone_offset -I../lib/segment_art -I../lib/moon_shape -I../utz
LDLIBS := -lm

.DEFAULT_GOAL := test

# One program per test file: add test_<name> to TESTS and list its sources
# as test_<name>_SRCS.
TESTS := test_zodiac test_planetary test_sun_events test_pet test_filesystem test_zone_offset test_display test_segment_art test_moon_shape test_watch_utility
TESTS += test_face_timer test_face_countdown test_face_moon_phase test_face_pet test_face_zodiac
TESTS += test_all_faces
test_zodiac_SRCS := test_zodiac.c ../lib/zodiac/zodiac.c ../lib/sunriset/sunriset.c
test_planetary_SRCS := test_planetary.c ../lib/planetary/planetary.c ../lib/sun_events/sun_events.c ../lib/sunriset/sunriset.c
test_sun_events_SRCS := test_sun_events.c ../lib/sun_events/sun_events.c ../lib/sunriset/sunriset.c
test_pet_SRCS := test_pet.c ../lib/pet/pet.c
# The real utz zone table and rule lookup.
test_zone_offset_SRCS := test_zone_offset.c ../lib/zone_offset/zone_offset.c ../utz/utz.c ../utz/zones.c
# filesystem.c with real littlefs, over a RAM flash; stubs/ stands in for the
# watch and movement headers it includes.
test_filesystem_SRCS := test_filesystem.c ../filesystem/filesystem.c ../littlefs/lfs.c ../littlefs/lfs_util.c ../lib/base64/base64.c
build/test_filesystem: CPPFLAGS += -Istubs -I../filesystem -I../littlefs -I../lib/base64
# The shared display code over the fake LCD in fakes/. watch_slcd.h includes the
# real watch.h, which needs a board pins.h (stubs/board) and gossamer's eic.h.
test_display_SRCS := test_display.c fakes/fake_lcd.c ../watch-library/shared/watch/watch_common_display.c
build/test_display: CPPFLAGS += -Ifakes -Istubs/board -I../watch-library/shared/watch -I../gossamer/common
# watch_utility.c against the real utz zone table and the real watch.h, which
# needs a board pins.h (stubs/board) and gossamer's headers. The test supplies
# watch_get_lcd_type().
test_watch_utility_SRCS := test_watch_utility.c ../watch-library/shared/watch/watch_utility.c ../utz/zones.c
build/test_watch_utility: CPPFLAGS += -Istubs/board -I../watch-library/shared/watch -I../gossamer/common
test_segment_art_SRCS := test_segment_art.c ../lib/segment_art/segment_art.c fakes/fake_lcd.c ../watch-library/shared/watch/watch_common_display.c
build/test_segment_art: CPPFLAGS += -Ifakes -Istubs/board -I../watch-library/shared/watch -I../gossamer/common
test_moon_shape_SRCS := test_moon_shape.c ../lib/moon_shape/moon_shape.c

# Face tests: one watch face on the harness in harness/, which stands in for
# movement and the hardware (see harness/harness.h). A new face test is
# test_face_<name>.c, test_face_<name> in TESTS, and its _SRCS line naming the
# face's .c. Tests include the face as "<type>/<name>_face.h".
# harness/ comes first so its pins.h is the one the real watch.h includes;
# stubs/ stays out, because its watch.h would shadow the real one.
HARNESS_SRCS := harness/harness.c harness/harness_hw.c fakes/fake_lcd.c \
    ../watch-library/shared/watch/watch_common_display.c ../watch-library/shared/watch/watch_utility.c \
    ../watch-library/shared/watch/watch_common_buzzer.c ../lib/zone_offset/zone_offset.c ../utz/utz.c ../utz/zones.c
FACE_CPPFLAGS := -Iharness -Ifakes -I.. -I../watch-faces -I../watch-library/shared/watch \
    -I../watch-library/shared/driver -I../gossamer/common -I../filesystem
build/test_face_%: CPPFLAGS += $(FACE_CPPFLAGS)
test_face_timer_SRCS := test_face_timer.c ../watch-faces/complication/timer_face.c $(HARNESS_SRCS)
test_face_countdown_SRCS := test_face_countdown.c ../watch-faces/complication/countdown_face.c $(HARNESS_SRCS)
test_face_moon_phase_SRCS := test_face_moon_phase.c ../watch-faces/complication/moon_phase_face.c \
    ../lib/moon_shape/moon_shape.c ../lib/segment_art/segment_art.c $(HARNESS_SRCS)
test_face_pet_SRCS := test_face_pet.c ../watch-faces/complication/pet_face.c \
    ../lib/pet/pet.c ../lib/segment_art/segment_art.c $(HARNESS_SRCS)
test_face_zodiac_SRCS := test_face_zodiac.c ../watch-faces/complication/zodiac_face.c \
    ../lib/zodiac/zodiac.c ../lib/sunriset/sunriset.c $(HARNESS_SRCS)

# The all-faces smoke test: every face watch-faces.mk lists, less the
# SKIP_BUILD entries in all_faces_skip.h, linked into one program with the
# libraries the faces use. build/all_faces.h includes each face's header and
# lists it in ALL_FACES(X), so a face added by template/watch_face.py needs no
# edit here.
SRCS :=
include ../watch-faces.mk
# The name after "SKIP_BUILD(" (11 characters), up to the comma.
SKIP_BUILD_FACES := $(shell grep '^SKIP_BUILD' all_faces_skip.h | cut -d, -f1 | cut -c12-)
ALL_FACE_SRCS := $(filter-out $(foreach f,$(SKIP_BUILD_FACES),%/$(f).c),$(patsubst ./%,../%,$(SRCS)))
SRCS :=
test_all_faces_SRCS := test_all_faces.c $(ALL_FACE_SRCS) $(HARNESS_SRCS) ../location/location.c \
    ../lib/sunriset/sunriset.c ../lib/base32/base32.c ../lib/base64/base64.c ../lib/chirpy_tx/chirpy_tx.c \
    ../lib/TOTP/sha1.c ../lib/TOTP/sha256.c ../lib/TOTP/sha512.c ../lib/TOTP/TOTP.c \
    ../lib/zodiac/zodiac.c ../lib/planetary/planetary.c ../lib/sun_events/sun_events.c ../lib/pet/pet.c \
    ../lib/segment_art/segment_art.c ../lib/moon_shape/moon_shape.c
# The faces are written for the ARM build: printf formats assume uint32_t is
# unsigned long, and totp_lfs_face uses strtok_r from the POSIX headers. The
# firmware build doesn't fail on warnings, and a face fresh from
# template/watch_face.py has unused variables, so here warnings don't fail the
# build either; the sanitizers are what this test checks.
build/test_all_faces: CPPFLAGS += $(FACE_CPPFLAGS) -Ibuild -I../location -I../lib/TOTP -I../lib/base32 \
    -I../lib/base64 -I../lib/chirpy_tx -DBUILD_GIT_HASH='"host"' -D_DEFAULT_SOURCE
build/test_all_faces: CFLAGS += -Wno-format -Wno-error
build/test_all_faces: build/all_faces.h
build/all_faces.h: ../watch-faces.mk all_faces_skip.h Makefile
	@mkdir -p build
	@{ echo '// Generated by test/Makefile from watch-faces.mk. Do not edit.'; \
	  for f in $(ALL_FACE_SRCS); do d=$${f%/*}; echo "#include \"$${d##*/}/$$(basename $$f .c).h\""; done; \
	  printf '#define ALL_FACES(X)'; \
	  for f in $(ALL_FACE_SRCS); do printf ' X(%s)' $$(basename $$f .c); done; echo; } > $@

.PHONY: test clean
test: $(addprefix build/,$(TESTS))
	@set -e; for t in $^; do ./$$t; done

.SECONDEXPANSION:
# Any header in test/ or lib/ triggers a rebuild, so a header-only change is never
# tested against a stale binary.
HEADERS := $(wildcard *.h stubs/*.h stubs/board/*.h fakes/*.h harness/*.h ../movement.h ../watch-faces/*/*.h ../lib/*/*.h ../filesystem/*.h ../location/*.h ../littlefs/*.h ../utz/*.h \
    ../watch-library/shared/watch/*.h)

build/%: $$($$*_SRCS) $(HEADERS)
	@mkdir -p build
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ $($*_SRCS) $(LDLIBS)

clean:
	rm -rf build
