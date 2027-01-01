#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include "calc.h"
#define PI 3.14159265358979323846


float quat_to_heading(float qi, float qj, float qk, float qr, float offset)
{
    float yaw = atan2f(2 * (qr * qk + qi * qj), 1 - 2 * (qj * qj + qk * qk)) * 180.0 / PI;
    float heading = -yaw + offset;
    if (heading < 0)    heading += 360;
    if (heading >= 360) heading -= 360;
    return heading;
}

float quat_to_pitch(float qi, float qj, float qk, float qr, float offset)
{
    float pitch = -asinf(2.0 * (qr * qj - qk * qi)) * 180.0 / PI;
    return pitch;
}

float x_coord(float heading,float distance, float curr_x){
    return curr_x + (cosf(heading*PI/180.0) * distance);
}

float y_coord(float heading,float distance, float curr_y){
    return curr_y + (sinf(heading*PI/180.0) * distance);
}

float elevation(float pitch, float distance, float curr_e){
    return curr_e + distance * sinf(pitch);
}