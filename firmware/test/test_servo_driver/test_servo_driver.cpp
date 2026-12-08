// ===========================================================================
//  test_servo_driver.cpp - Step 3.3: prove the servo driver's arithmetic
//
//  What is tested here: the two pure functions in ServoDriver.h.
//    - clamp_pulse_us(): no request can leave a servo's safe range.
//    - duty_from_pulse_us(): the pulse the hardware makes is the one we asked
//      for, to within half a PWM step.
//  What is NOT tested here: the analogWrite() calls themselves. Those need the
//  real Teensy, and are checked on the logic analyser (Step 3.3 acceptance).
//
//  Run with:  cd firmware && pio test -e native
// ===========================================================================

#include <unity.h>         // the Unity test framework: TEST_ASSERT_* and RUN_TEST
#include <cmath>           // std::fabs, the absolute value of a double
#include "ServoDriver.h"   // the functions under test, and config.h with it

void setUp(void) {}    // runs before each test: nothing to reset, the functions keep no state
void tearDown(void) {} // runs after each test: nothing to clean up

// ---------------------------------------------------------------------------
// is_valid(): the two real arms and two real joints exist, nothing else does.
// Index 2 is the first one past the end of a 2-entry table.
// ---------------------------------------------------------------------------
void test_is_valid_accepts_real_servos_only(void)
{
  TEST_ASSERT_TRUE(servo::is_valid(0, cfg::PROX));  // down arm, proximal
  TEST_ASSERT_TRUE(servo::is_valid(1, cfg::DIST));  // top arm, distal
  TEST_ASSERT_FALSE(servo::is_valid(2, cfg::PROX)); // there is no arm 2
  TEST_ASSERT_FALSE(servo::is_valid(0, 2));         // there is no joint 2
}

// ---------------------------------------------------------------------------
// A request already inside the range passes through untouched.
// 1500 us lies inside the proximal's 600-1830 us.
// ---------------------------------------------------------------------------
void test_clamp_leaves_safe_pulse_unchanged(void)
{
  TEST_ASSERT_EQUAL_UINT16(1500, servo::clamp_pulse_us(0, cfg::PROX, 1500));
}

// ---------------------------------------------------------------------------
// Above the ceiling -> the ceiling. For the proximal the ceiling is ZERO,
// the level pose: asking for 2000 us must never lift the arm above level.
// ---------------------------------------------------------------------------
void test_clamp_holds_proximal_at_level_ceiling(void)
{
  TEST_ASSERT_EQUAL_UINT16(1830, servo::clamp_pulse_us(0, cfg::PROX, 2000));
  TEST_ASSERT_EQUAL_UINT16(1830, servo::clamp_pulse_us(1, cfg::PROX, 65535)); // largest uint16_t
}

// ---------------------------------------------------------------------------
// Below the floor -> the floor. 0 us is the most extreme low request.
// ---------------------------------------------------------------------------
void test_clamp_holds_pulse_at_floor(void)
{
  TEST_ASSERT_EQUAL_UINT16(600, servo::clamp_pulse_us(0, cfg::PROX, 400));
  TEST_ASSERT_EQUAL_UINT16(900, servo::clamp_pulse_us(1, cfg::DIST, 0));
}

// ---------------------------------------------------------------------------
// Each arm has its OWN distal ceiling (its own distal ZERO): 1860 us for the
// down arm, 1900 us for the top arm. The same request of 1900 us is clamped
// on arm 0 but allowed on arm 1. This catches the two rows of the table
// being swapped.
// ---------------------------------------------------------------------------
void test_clamp_uses_each_arms_own_distal_ceiling(void)
{
  TEST_ASSERT_EQUAL_UINT16(1860, servo::clamp_pulse_us(0, cfg::DIST, 1900)); // down arm: clamped
  TEST_ASSERT_EQUAL_UINT16(1900, servo::clamp_pulse_us(1, cfg::DIST, 1900)); // top arm: allowed
}

// ---------------------------------------------------------------------------
// The limits themselves are safe values and must pass unchanged: the range
// is inclusive at both ends, so asking for exactly 600 or 1830 us gets
// exactly that.
// ---------------------------------------------------------------------------
void test_clamp_accepts_the_exact_limits(void)
{
  TEST_ASSERT_EQUAL_UINT16(600, servo::clamp_pulse_us(0, cfg::PROX, 600));
  TEST_ASSERT_EQUAL_UINT16(1830, servo::clamp_pulse_us(0, cfg::PROX, 1830));
}

// ---------------------------------------------------------------------------
// The worked examples from ServoDriver.h and ServoDriver.cpp, checked:
//   1500 us at 333 Hz -> 8184 steps
//   1500 us at 100 Hz -> 2458 steps
//   1830 us at 333 Hz -> 9984 steps
// ---------------------------------------------------------------------------
void test_duty_matches_worked_examples(void)
{
  TEST_ASSERT_EQUAL_UINT32(8184, servo::duty_from_pulse_us(1500, 333));
  TEST_ASSERT_EQUAL_UINT32(2458, servo::duty_from_pulse_us(1500, 100));
  TEST_ASSERT_EQUAL_UINT32(9984, servo::duty_from_pulse_us(1830, 333));
}

// ---------------------------------------------------------------------------
// The intermediate product must not overflow. 2500 us at 333 Hz:
//   2500 * 333 * 16384 = 13 639 680 000, over three times the 32-bit maximum.
//   In 64 bits: (13 639 680 000 + 500 000) / 1 000 000 = 13640 steps.
// A 32-bit version would wrap and return a small, wrong number.
// ---------------------------------------------------------------------------
void test_duty_does_not_overflow(void)
{
  TEST_ASSERT_EQUAL_UINT32(13640, servo::duty_from_pulse_us(2500, 333));
}

// ---------------------------------------------------------------------------
// For EVERY whole-microsecond pulse inside every servo's safe range, rebuild
// the pulse the hardware will really make from the duty, and check it is
// within half a PWM step of what was asked:
//
//   real_us = duty * 1 000 000 / (hz * 16384)
//   step_us = 1 000 000 / (hz * 16384)   (0.18 us at 333 Hz, 0.61 us at 100 Hz)
//   |real_us - us| <= step_us / 2
//
// This is the property the Step 3.3 acceptance ("within 10 us") relies on,
// with a margin of more than 30 times.
// ---------------------------------------------------------------------------
void test_duty_round_trip_within_half_a_step(void)
{
  for (uint8_t arm = 0; arm < cfg::N_ARMS; arm++) // both arms
  {
    for (uint8_t joint = 0; joint < cfg::N_JOINTS; joint++) // both joints
    {
      const double hz = cfg::PWM_HZ[joint];                     // this joint's frame rate
      const double steps = static_cast<double>(1u << cfg::PWM_BITS); // 16384
      const double step_us = 1e6 / (hz * steps);                // length of one PWM step
      for (uint16_t us = cfg::PULSE_MIN_US[arm][joint]; us <= cfg::PULSE_MAX_US[arm][joint]; us++)
      {
        const uint32_t duty = servo::duty_from_pulse_us(us, cfg::PWM_HZ[joint]); // what we would send
        const double real_us = duty * 1e6 / (hz * steps);                         // what the servo gets
        // Unity's own double asserts are switched off by default, so compare
        // here in double and hand Unity only the true/false answer.
        TEST_ASSERT_TRUE(std::fabs(real_us - us) <= step_us / 2.0 + 1e-9);        // half a step, plus rounding noise
      }
    }
  }
}

int main(int, char **)
{
  UNITY_BEGIN();                                         // start counting passes and failures
  RUN_TEST(test_is_valid_accepts_real_servos_only);      // index checks
  RUN_TEST(test_clamp_leaves_safe_pulse_unchanged);      // clamp: inside
  RUN_TEST(test_clamp_holds_proximal_at_level_ceiling);  // clamp: above
  RUN_TEST(test_clamp_holds_pulse_at_floor);             // clamp: below
  RUN_TEST(test_clamp_uses_each_arms_own_distal_ceiling); // clamp: per-arm table
  RUN_TEST(test_clamp_accepts_the_exact_limits);         // clamp: edges
  RUN_TEST(test_duty_matches_worked_examples);           // duty: hand-checked values
  RUN_TEST(test_duty_does_not_overflow);                 // duty: 64-bit maths
  RUN_TEST(test_duty_round_trip_within_half_a_step);     // duty: every pulse in range
  return UNITY_END();                                    // report, and fail the run if any test failed
}
