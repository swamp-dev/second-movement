// What test_all_faces.c leaves out, one entry per face, each with its reason.
// The list should shrink: when a bug's fix lands, its entry goes.
//
// SKIP_BUILD(face, reason): the face can't be compiled on the host, because it
// drives the SAM L22's peripherals directly. test/Makefile reads these lines
// (one per line, name first) and leaves the face's .c out of the build.
//
// SKIP_RUN(face, reason): the face builds but its run fails, citing the open
// bug issue. To see the failure, take the entry out and run
// ALL_FACES_ONLY=<face> build/test_all_faces.
//
// SKIP_GLYPHS(face, reason): the run passes, but the face draws segment
// patterns that aren't characters, so the "every position reads as a
// character or a blank" check is off for it. Memory and UB checks still run.

SKIP_BUILD(light_sensor_face, "reads the IR sensor through adc.h and the HAL_GPIO_IR_* pins")
SKIP_BUILD(irda_upload_face, "receives over the IR UART (uart.h, eic.h)")
SKIP_BUILD(peek_memory_face, "reads the RTC's registers from sam.h")

SKIP_RUN(countdown_face, "#60: a 7-character bottom row reads past the classic LCD table")
SKIP_RUN(timer_face, "#60: a 7-character bottom row reads past the classic LCD table")
SKIP_RUN(finetune_face, "#60: a 7-character bottom row reads past the classic LCD table")
SKIP_RUN(tomato_face, "#60: a 7-character bottom row reads past the classic LCD table")
SKIP_RUN(world_clock2_face, "#60: a 7-character bottom row reads past the classic LCD table")
SKIP_RUN(set_time_face, "#58: the year wraps to 2020 east of UTC, giving a zero date and an out-of-bounds read")
SKIP_RUN(totp_lfs_face, "#64: modulo by zero with no records")
SKIP_RUN(interval_face, "#142: stack buffer overflow writing the bottom row")
SKIP_RUN(endless_runner_face, "#143: 1 << 31 on an int in display_obstacles")

SKIP_GLYPHS(moon_phase_face, "draws the moon's shape with segment_art_draw")
SKIP_GLYPHS(pet_face, "draws the pet sprite with segment_art_draw")
SKIP_GLYPHS(blackjack_face, "draws card symbols with watch_set_pixel")
SKIP_GLYPHS(higher_lower_game_face, "draws card symbols with watch_set_pixel")
SKIP_GLYPHS(tide_face, "draws the tide level with watch_set_pixel")
SKIP_GLYPHS(advanced_alarm_face, "draws the buzzer volume as bars with watch_set_pixel")
SKIP_GLYPHS(temperature_logging_face, "#116: a T in the custom top-left lights a segment of position 10")
