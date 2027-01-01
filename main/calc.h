// Orientation and position maths for the rangefinder.
#pragma once

// Turn the BNO085 rotation vector (quaternion) into a compass heading.
// Returns 0..360 degrees, 0 = north, counting clockwise. offset is added
// to the result (for example -9.0 for true north in Seoul).
float quat_to_heading(float qi, float qj, float qk, float qr, float offset);
float quat_to_pitch(float qi, float qj, float qk, float qr, float offset);

// Move from a current position by distance along heading (degrees).
float x_coord(float heading, float distance, float curr_x);
float y_coord(float heading, float distance, float curr_y);
float elevation(float pitch, float distance, float curr_e);