// ===========================================================================
//  config.h - Step 3.3: every number that describes the rig's wiring and
//  safe pulse range, in one place
//
//  Purpose: nothing else in the firmware may know a pin number or a servo's
//  pulse limits. ServoDriver reads them from here, and everything above it
//  (RobotArm, TrialRunner) talks in "arm 0, distal joint, 1450 us". So when
//  the rig is rewired, or a servo is replaced (the EMAX -> Savox swap of
//  2026-12-08, PROJECT.md D2), only this file changes.
//
//  Every value is `constexpr`: a constant the compiler knows while it builds.
//  It costs no memory at run time and can never be changed by accident while
//  the program runs.
//
//  Arm numbering (PROJECT.md 2.8):
//    arm 0 = the DOWN arm, touching the participant's REAL hand
//    arm 1 = the TOP arm, touching the RUBBER hand
//  Sign convention, restated because the two arms are told apart here:
//    t_rubber = t_real + delta. Positive delta means the REAL hand (arm 0) is
//    touched first.
// ===========================================================================

#pragma once
// ^ Include this file's contents only once per compiled file, however many
//   headers pull it in.

#include <cstdint>
// ^ uint8_t, uint16_t, uint32_t: integers whose bit width is guaranteed.

namespace cfg
{
  // ---- How many of each thing ---------------------------------------------

  constexpr uint8_t N_ARMS = 2;   // down arm (real hand) and top arm (rubber hand)
  constexpr uint8_t N_JOINTS = 2; // proximal (makes the tap) and distal (selects the site)
  constexpr uint8_t N_SITES = 5;  // the five stimulation sites (PROJECT.md 1.4)

  // ---- Joint indices --------------------------------------------------------
  // Plain numbers used to index the [arm][joint] tables below, so a table
  // written as {proximal value, distal value} reads in the same order as
  // these two lines.
  constexpr uint8_t PROX = 0; // proximal joint: JX PDI-4409MG, timing-critical
  constexpr uint8_t DIST = 1; // distal joint: Savox SH-0257MG (was EMAX ES9257)

  // ---- Which Teensy pin drives which servo ----------------------------------
  // PIN[arm][joint]. Decided 2026-11-23 from the pin table in the Teensy core
  // (docs/geometry.md, "Wiring"). Each pin goes through the 74AHCT125 and a
  // 1 kohm resistor to its servo (hardware/wiring/v3-as-built.json).
  //
  // WARNING: pins that share a FlexPWM submodule are forced to share one
  // frequency. Pins 2 and 3 are the A and B channels of one submodule, pins 6
  // and 9 of another. That is WHY both proximals sit on 2 and 3 and both
  // distals on 6 and 9: each pair can then run at its own rate. Moving a servo
  // to another pin can silently change its partner's frequency, so check any
  // change on the logic analyser.
  constexpr uint8_t PIN[N_ARMS][N_JOINTS] = {
      {2, 9}, // arm 0, down arm (real hand):    proximal pin 2, distal pin 9
      {3, 6}, // arm 1, top arm (rubber hand):   proximal pin 3, distal pin 6
  };

  // ---- PWM frame rate per joint type ----------------------------------------
  // PWM_HZ[joint]. One rate per joint TYPE, never per arm, because the two
  // proximals share a timer and so do the two distals (see PIN above).
  //   Proximal 333 Hz: the PDI is rated for 330 Hz (PROJECT.md 2.1). A new
  //     frame every 3.003 ms means a new command waits at most 3 ms.
  //   Distal 100 Hz: chosen for the EMAX in Step 3.1 (it buzzed at 200 Hz and
  //     above). Kept for the Savox until Step 3.1 is repeated on it; if it is
  //     quiet at 333 Hz, both rates can become 333.
  constexpr uint32_t PWM_HZ[N_JOINTS] = {333, 100};

  // ---- PWM resolution --------------------------------------------------------
  // analogWriteResolution() is global on the Teensy: one setting for every pin.
  // 14 bits = 2^14 = 16384 steps per frame. Worked example of the step size:
  //   at 333 Hz a frame lasts 1 000 000 / 333 = 3003 us -> 3003 / 16384 = 0.18 us
  //   at 100 Hz a frame lasts 1 000 000 / 100 = 10000 us -> 10000 / 16384 = 0.61 us
  // Both are far finer than the PDI's 2 us dead band (PROJECT.md 2.8).
  constexpr uint8_t PWM_BITS = 14;

  // ---- Safe pulse range for every servo, in microseconds ---------------------
  // PULSE_MIN_US[arm][joint] and PULSE_MAX_US[arm][joint]. ServoDriver clamps
  // every request into [min, max], so no command can drive a joint past them.
  //
  // Proximal (PDI), both arms, from docs/geometry.md:
  //   max 1830 us = ZERO, the pulse at which the proximal link is level. The
  //     arm is never commanded above level, so ZERO is the ceiling. FEWER
  //     microseconds move the arm DOWN, towards the hand.
  //   min 600 us = a floor inside the 500-2500 us measured in Step 3.1, with a
  //     margin.
  //
  // Distal: THESE ARE THE EMAX NUMBERS. The Savox replaces the EMAX
  //   (PROJECT.md D2); after Step 3.1 on the Savox and the horn refit, put its
  //   measured range and each arm's new distal ZERO here.
  //   min 900 us = the EMAX's operating floor (Step 3.1).
  //   max = each arm's distal ZERO, its start pose: 1860 us (down arm, arm 0)
  //     and 1900 us (top arm, arm 1).
  constexpr uint16_t PULSE_MIN_US[N_ARMS][N_JOINTS] = {
      {600, 900}, // arm 0 (down): proximal floor, distal floor
      {600, 900}, // arm 1 (top):  proximal floor, distal floor
  };
  constexpr uint16_t PULSE_MAX_US[N_ARMS][N_JOINTS] = {
      {1830, 1860}, // arm 0 (down): proximal ZERO (level), distal ZERO
      {1830, 1900}, // arm 1 (top):  proximal ZERO (level), distal ZERO
  };

} // namespace cfg
