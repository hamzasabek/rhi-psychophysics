// ===========================================================================
//  ServoDriver.cpp - Step 3.3: the hardware half of ServoDriver
//
//  The only file in the firmware that calls analogWrite(),
//  analogWriteFrequency() or analogWriteResolution(). The arithmetic it
//  relies on (clamping, pulse -> duty) lives in ServoDriver.h, where the
//  native tests can reach it.
//
//  Only the Teensy build compiles this file: the native unit tests do not
//  build src/, so Arduino.h is never needed on the PC.
// ===========================================================================

#include <Arduino.h>       // analogWrite, analogWriteFrequency, analogWriteResolution
#include "ServoDriver.h"   // the class declared here, and the pure helpers

// ---------------------------------------------------------------------------
// begin(): prepare the four PWM pins. Called once, from setup().
//
// Order matters:
//   1. Resolution first. It is one global setting, and the duty values we
//      compute assume 14 bits (16384 steps per frame).
//   2. Then each pin's frame rate. Setting pin 2 to 333 Hz also sets pin 3
//      (same FlexPWM submodule), and setting it again for pin 3 changes
//      nothing, so the loop can simply set every pin.
//   3. Then duty 0 on every pin: 0 steps HIGH, so the wire stays LOW and the
//      servo receives no pulses. The servos only move once a higher layer
//      asks for a pulse, never just because the Teensy powered up.
// ---------------------------------------------------------------------------
void ServoDriver::begin()
{
  analogWriteResolution(cfg::PWM_BITS); // 14 bits: 16384 steps per frame, for every PWM pin

  for (uint8_t arm = 0; arm < cfg::N_ARMS; arm++) // both arms
  {
    for (uint8_t joint = 0; joint < cfg::N_JOINTS; joint++) // both joints of this arm
    {
      const uint8_t pin = cfg::PIN[arm][joint];                         // which pin drives this servo
      analogWriteFrequency(pin, static_cast<float>(cfg::PWM_HZ[joint])); // its timer's frame rate
      analogWrite(pin, 0);                                              // no pulses yet: wire held LOW
    }
  }
}

// ---------------------------------------------------------------------------
// set_pulse_us(): send one servo a pulse of `us` microseconds, every frame,
// until told otherwise.
//
// Steps:
//   1. Refuse an arm or joint that does not exist (return 0, send nothing).
//   2. Clamp the request into that servo's safe range (config.h).
//   3. Convert the safe pulse into PWM steps for that joint's frame rate.
//   4. Hand the steps to the hardware, which repeats the pulse every frame
//      with no further work from us.
//
// Worked example: set_pulse_us(1, cfg::PROX, 2000)
//   arm 1 exists, PROX exists              -> carry on
//   clamp 2000 into 600-1830               -> 1830 us (the level ceiling)
//   duty_from_pulse_us(1830, 333)          -> 1830 * 333 * 16384 / 1e6 = 9984.2 -> 9984 steps
//   analogWrite(pin 3, 9984)               -> 9984/16384 of a 3003 us frame = 1829.98 us HIGH
//   returns 1830                           -> the caller can see it was clamped
// ---------------------------------------------------------------------------
uint16_t ServoDriver::set_pulse_us(uint8_t arm, uint8_t joint, uint16_t us)
{
  if (!servo::is_valid(arm, joint))
  {
    return 0; // no such servo: send nothing, and say so with 0
  }

  const uint16_t safe_us = servo::clamp_pulse_us(arm, joint, us);              // never past the limits
  const uint32_t duty = servo::duty_from_pulse_us(safe_us, cfg::PWM_HZ[joint]); // us -> PWM steps
  analogWrite(cfg::PIN[arm][joint], duty);                                     // the hardware repeats it every frame
  return safe_us;                                                              // what was really sent
}

// ---------------------------------------------------------------------------
// detach_all(): stop the pulses on every servo pin.
//
// Duty 0 holds each wire LOW. A servo with no pulses stops driving its motor;
// the PDI then holds roughly in place by gear friction. Whether the Savox
// holds or goes limp without pulses is to be seen in Step 3.1 on the Savox.
// ---------------------------------------------------------------------------
void ServoDriver::detach_all()
{
  for (uint8_t arm = 0; arm < cfg::N_ARMS; arm++) // both arms
  {
    for (uint8_t joint = 0; joint < cfg::N_JOINTS; joint++) // both joints
    {
      analogWrite(cfg::PIN[arm][joint], 0); // 0 steps HIGH: no pulse
    }
  }
}
