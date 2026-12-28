/* Which bytes of their reports hold the pedals of old Logitech wheels that describe gas and brake as one axis only.
 * The table is adapted from LogitechWheel.separatePedalWheels in InputConfig,
 * https://github.com/ryleighnewman/InputConfig/blob/main/InputConfig/Services/Devices/LogitechWheel.swift
 * Nobody has tried it with such a wheel here. It leaves out the wheels that SDL reads itself.
 *
 * MIT License
 *
 * Copyright (c) 2026 Ryleigh Newman
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
#ifndef KIT_DINPUT_OLD_PEDALS_H
#define KIT_DINPUT_OLD_PEDALS_H

#include <stdint.h>

static const struct OldPedals { uint16_t product; int gas, brake; } old_pedals[] = { /* maker 046D; 255 is not pressed */
    {0xca04, 5, 6}, /* Formula Vibration */
    {0xc295, 4, 5}, /* MOMO Force */
    {0xca03, 4, 5}, /* MOMO Racing */
    {0xc293, 4, 5}, /* Formula Force GP */
    {0xc20e, 3, 4}, /* Formula GP */
};

#endif
