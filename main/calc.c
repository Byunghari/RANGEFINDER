#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include "calc.h"

float quat_to_heading(float qi, float qj, float qk, float qr, float offset)
{
    float yaw = atan2(2 * (qr * qk + qi * qj), 1 - 2 * (qj * qj + qk * qk)) * 180.0 / M_PI;
    float heading = -yaw + offset;
    if (heading < 0)    heading += 360;
    if (heading >= 360) heading -= 360;
    return heading;
}

float x_coord(float heading,float distance, float curr_x){
    return curr_x + (cosf(heading*M_pi/180) * distance);
}

float y_coord(float heading,float distance, float curr_y){
    return curr_y + (sinf(heading*M_pi/180) * distance);
}
