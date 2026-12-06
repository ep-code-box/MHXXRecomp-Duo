#pragma once
#include <stdbool.h>
void hunterarts_init(void);
void hunterarts_press(unsigned slot); // Logical equipped slot 0..2, never a controller combo.
void hunterarts_cancel(void);
void hunterarts_input_allowed(bool allowed);
