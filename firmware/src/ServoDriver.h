// ===========================================================================
//  ServoDriver.h - Step 3.3: the only module that turns "this joint, this
//  many microseconds" into a signal on a pin
//
//  Layers point one way (CLAUDE.md rule 6):
//      TrialRunner -> RobotArm -> ServoDriver -> hardware
//  ServoDriver knows pins and the PWM hardware; it knows nothing about sites,
//  taps or trials. RobotArm will ask it for pulses; it never calls upward.
//
//  Why pulses and not degrees: an angle depends on where the horn happens to
//  sit on the servo's splined shaft, so the same angle is a different pulse
//  after every horn refit. Every taught number in this project (AIM, CONTACT,
//  ZERO) is therefore a pulse width in microseconds (docs/geometry.md).
//
//  This header holds two kinds of thing:
//    1. Two pure functions (clamp_pulse_us, duty_from_pulse_us). They only do
//       arithmetic, so the native unit tests run them on the PC with no Teensy.
//    2. The ServoDriver class, whose methods touch the PWM hardware. They live
//       in ServoDriver.cpp, which only the Teensy build compiles.
// ===========================================================================

#pragma once
// ^ Include this file's contents only once per compiled file.

#include <cstdint>  // uint8_t, uint16_t, uint32_t, uint64_t
#include "config.h" // pins, rates and pulse limits: the numbers this module uses

namespace servo
{
  // ---------------------------------------------------------------------------
  // is_valid(): true if `arm` and `joint` name a servo that exists.
  //
  // The tables in config.h are fixed-size arrays. Reading PIN[5][0] would read
  // memory that belongs to something else, which C++ does not stop. So every
  // public entry point checks its indices with this first.
  //
  // Example: is_valid(1, cfg::DIST) -> true (top arm, distal joint)
  //          is_valid(2, cfg::PROX) -> false (there is no arm 2)
  // ---------------------------------------------------------------------------
  inline bool is_valid(uint8_t arm, uint8_t joint)
  {
    return arm < cfg::N_ARMS && joint < cfg::N_JOINTS; // both inside their tables
  }

  // ---------------------------------------------------------------------------
  // clamp_pulse_us(): force a requested pulse into that servo's safe range.
  //
  // This is a SAFETY property, not a convenience: whatever any higher layer
  // asks for, a joint is never driven past the limits in config.h. A request
  // outside the range goes TO the limit, not past it and not ignored.
  //
  // Pre-condition: is_valid(arm, joint). The callers check that first.
  //
  // Worked examples (limits from config.h):
  //   arm 0, proximal, ask 2000 us -> above the 1830 us ceiling -> 1830 us
  //   arm 0, proximal, ask  400 us -> below the  600 us floor   ->  600 us
  //   arm 0, proximal, ask 1500 us -> inside the range          -> 1500 us
  //   arm 0, distal,   ask 1900 us -> above arm 0's 1860 ceiling -> 1860 us
  //   arm 1, distal,   ask 1900 us -> exactly arm 1's ceiling    -> 1900 us
  // ---------------------------------------------------------------------------
  inline uint16_t clamp_pulse_us(uint8_t arm, uint8_t joint, uint16_t us)
  {
    const uint16_t lo = cfg::PULSE_MIN_US[arm][joint]; // this servo's floor
    const uint16_t hi = cfg::PULSE_MAX_US[arm][joint]; // this servo's ceiling
    if (us < lo)
    {
      return lo; // too short: send the floor instead
    }
    if (us > hi)
    {
      return hi; // too long: send the ceiling instead
    }
    return us; // already safe: send it unchanged
  }

  // ---------------------------------------------------------------------------
  // duty_from_pulse_us(): how many PWM steps of the frame must be HIGH so the
  // servo sees a pulse of `us` microseconds at a frame rate of `hz`.
  //
  // The PWM hardware divides every frame into 2^PWM_BITS = 16384 steps and
  // keeps the pin HIGH for `duty` of them. The pulse lasts duty/16384 of a
  // frame, and a frame lasts 1 000 000 / hz microseconds, so:
  //
  //     pulse_us = duty / 16384 * 1 000 000 / hz
  //  => duty     = pulse_us * hz * 16384 / 1 000 000
  //
  // Worked example, 1500 us at 333 Hz:
  //     1500 * 333 * 16384        = 8 183 808 000
  //     + 500 000 (to round)       = 8 184 308 000
  //     / 1 000 000 (integer)      = 8184 steps
  //   Check: 8184 / 16384 * 1 000 000 / 333 = 1500.04 us. Error 0.04 us.
  //
  // Worked example, 1500 us at 100 Hz:
  //     1500 * 100 * 16384 = 2 457 600 000 -> + 500 000 -> / 1 000 000 = 2458
  //   Check: 2458 / 16384 * 1 000 000 / 100 = 1500.24 us. Error 0.24 us.
  //
  // Why 64-bit: the middle product 8 183 808 000 is bigger than the largest
  // 32-bit unsigned number (4 294 967 295), so a 32-bit sum would wrap around
  // and give nonsense. uint64_t holds it easily.
  //
  // Why "+ 500 000 then divide": integer division always rounds DOWN. Adding
  // half the divisor first turns that into rounding to the NEAREST step, so
  // the error is at most half a step (0.09 us at 333 Hz, 0.31 us at 100 Hz).
  // ---------------------------------------------------------------------------
  inline uint32_t duty_from_pulse_us(uint16_t us, uint32_t hz)
  {
    const uint64_t steps_per_frame = uint64_t{1} << cfg::PWM_BITS;   // 2^14 = 16384
    const uint64_t scaled = uint64_t{us} * hz * steps_per_frame;     // us * Hz * steps, in 64 bits
    return static_cast<uint32_t>((scaled + 500000u) / 1000000u);     // round to nearest whole step
  }

} // namespace servo

// ===========================================================================
//  ServoDriver: owns the four servo pins.
//
//  Exactly one ServoDriver exists (created in main.cpp). It holds no state of
//  its own: the PWM hardware itself remembers each pin's pulse and repeats it
//  every frame. Nothing is allocated while the program runs (CLAUDE.md rule 3).
// ===========================================================================
class ServoDriver
{
public:
  // Set the PWM resolution and each pin's frame rate, and start every pin
  // with NO pulses (the wire held LOW). Call once, from setup().
  void begin();

  // Send `us` microseconds to one servo, clamped to its safe range first.
  // Returns the pulse actually sent (after clamping), or 0 if `arm` or
  // `joint` does not exist, in which case nothing is sent.
  uint16_t set_pulse_us(uint8_t arm, uint8_t joint, uint16_t us);

  // Stop the pulses on all four pins (each wire held LOW).
  void detach_all();
};
