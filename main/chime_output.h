#pragma once

#include <stddef.h>
#include <stdint.h>

enum { CHIME_SAMPLE_RATE = 16000 };

void chime_output_init(void (*play_request)(int));
void chime_output_submit(int request);
void chime_output_begin(void);
void chime_output_write(const int16_t *samples, size_t frames);
void chime_output_end(void);
