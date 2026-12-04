/*****************************************************************************
* | File      	:   TOUCH.c
* | Author      :   Waveshare Team
* | Function    :   TOUCH Interface Functions
* | Info        :
*----------------
* |	This version:   V1.0
* | Date        :   2025-03-20
* | Info        :   
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documnetation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of theex Software, and to permit persons to  whom the Software is
# furished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS OR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
# THE SOFTWARE.
******************************************************************************/
#include "Touch.h"
#include "DEV_Config.h"

Touch_Struct TOUCH;
static int s_write_result;
static int s_read_result;
static uint8_t read_touchpad_data[8];
static const uint8_t read_touchpad_cmd[11] = {0xb5, 0xab, 0xa5, 0x5a, 0x0, 0x0, 0x0, 0x08, 0x0, 0x0, 0x0};

/******************************************************************************
function :	Send n byte of data to the specified register of TOUCH
parameter:
******************************************************************************/
static bool Touch_I2C_Write_nByte(const uint8_t buf[], uint8_t len) {
    s_write_result = i2c_write_timeout_us(TOUCH_I2C_PORT, TOUCH_I2C_ADDR, buf, len, false, 10000);
    return s_write_result == len;
}

/******************************************************************************
function :	Read n byte of data from the specified register of TOUCH
parameter:
******************************************************************************/
static bool Touch_I2C_Read_nByte(uint8_t buf[], uint8_t len) {
    s_read_result = i2c_read_timeout_us(TOUCH_I2C_PORT, TOUCH_I2C_ADDR, buf, len, false, 10000);
    return s_read_result == len;
}

/******************************************************************************
function :	Read the current status of TOUCH
parameter:
******************************************************************************/
bool Touch_Read_State(void){
    s_read_result = 0;
    TOUCH = (Touch_Struct){0};
    if (!Touch_I2C_Write_nByte(read_touchpad_cmd, sizeof(read_touchpad_cmd)) ||
        !Touch_I2C_Read_nByte(read_touchpad_data, sizeof(read_touchpad_data))) {
        return false;
    }
    if (read_touchpad_data[1] != 1) {
        return true;
    }
    uint16_t point_x = ((uint16_t)(read_touchpad_data[2] & 0x0f) << 8) | read_touchpad_data[3];
    uint16_t point_y = ((uint16_t)(read_touchpad_data[4] & 0x0f) << 8) | read_touchpad_data[5];
    if (point_x > 640 || point_y > 172) {
        return false;
    }
    if (point_x >= 640) point_x = 639;
    if (point_y >= 172) point_y = 171;
    TOUCH.Finger_Num = 1;
    TOUCH.Point1_x = point_y;
    TOUCH.Point1_y = 639 - point_x;
    return true;
}

void Touch_Print_Last(void)
{
    printf("touch raw: write=%d read=%d data=%02x %02x %02x %02x %02x %02x %02x %02x\n",
           s_write_result, s_read_result, read_touchpad_data[0], read_touchpad_data[1],
           read_touchpad_data[2], read_touchpad_data[3], read_touchpad_data[4],
           read_touchpad_data[5], read_touchpad_data[6], read_touchpad_data[7]);
}

