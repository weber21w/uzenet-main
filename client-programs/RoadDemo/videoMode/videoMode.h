/*
 * RoadDemo span video mode: C prototypes
 *
 * span_rows[r] points at row r(r >= SPAN_ROW0: rows above are not shown), anywhere in RAM (usually in span_buf). A row is:
 *   count, then count pairs of (colour, length-1)
 * Colours are BBGGGRRR. Every run is at least 2 pixels and a row's runs add up
 * to exactly SCREEN_W pixels, or the picture loses sync.
 * A row pointer is two bytes: a frame must not start between the two writes
 * (see span_set_row() in RoadDemo.c).
 */
#pragma once

extern unsigned char span_buf[];
extern unsigned char * volatile span_rows[];
extern volatile unsigned char span_line0;	//sync_pulse when the last frame started
extern unsigned char blank_line[];
extern unsigned char strip_text[];	//the text strip: STRIP_COLS glyph indices(strip_font, data/data.inc)
	//the row shown when not ready: 1, colour, SCREEN_W-1

