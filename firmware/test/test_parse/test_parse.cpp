// ===========================================================================
//  test_parse.cpp - Step 3.3: prove the SERVO command parser is strict
//
//  A misread pulse width moves a servo somewhere nobody asked for, so these
//  tests check both directions: good lines are read exactly, and lines that
//  are only NEARLY right are refused (protocol.h: single spaces, digits only,
//  nothing after <us>).
//
//  Run with:  cd firmware && pio test -e native
// ===========================================================================

#include <unity.h>    // the Unity test framework
#include "parse.h"    // the functions under test

void setUp(void) {}    // nothing to reset: the parser keeps no state
void tearDown(void) {} // nothing to clean up

// ---------------------------------------------------------------------------
// The two well-formed examples from protocol.h and parse.h are read exactly.
// ---------------------------------------------------------------------------
void test_servo_args_reads_good_lines(void)
{
  uint8_t arm = 99, joint = 99; // start with values the parser must overwrite
  uint16_t us = 0;              // likewise

  TEST_ASSERT_TRUE(parse::servo_args("0 prox 1500", arm, joint, us));
  TEST_ASSERT_EQUAL_UINT8(0, arm);          // down arm
  TEST_ASSERT_EQUAL_UINT8(cfg::PROX, joint); // proximal
  TEST_ASSERT_EQUAL_UINT16(1500, us);       // the pulse asked for

  TEST_ASSERT_TRUE(parse::servo_args("1 dist 1450", arm, joint, us));
  TEST_ASSERT_EQUAL_UINT8(1, arm);          // top arm
  TEST_ASSERT_EQUAL_UINT8(cfg::DIST, joint); // distal
  TEST_ASSERT_EQUAL_UINT16(1450, us);
}

// ---------------------------------------------------------------------------
// The parser does not judge whether an arm EXISTS (ServoDriver does), and it
// accepts the extreme values of each type: arm 255, pulse 0 and 65535.
// ---------------------------------------------------------------------------
void test_servo_args_accepts_type_extremes(void)
{
  uint8_t arm = 0, joint = 0;
  uint16_t us = 1;
  TEST_ASSERT_TRUE(parse::servo_args("255 dist 65535", arm, joint, us));
  TEST_ASSERT_EQUAL_UINT8(255, arm);
  TEST_ASSERT_EQUAL_UINT16(65535, us);
  TEST_ASSERT_TRUE(parse::servo_args("2 prox 0", arm, joint, us));
  TEST_ASSERT_EQUAL_UINT8(2, arm);   // arm 2: read fine, refused later by ServoDriver
  TEST_ASSERT_EQUAL_UINT16(0, us);   // 0 us: read fine, clamped later to the floor
}

// ---------------------------------------------------------------------------
// Everything that is nearly right must be refused. Each line differs from a
// good one in exactly one way.
// ---------------------------------------------------------------------------
void test_servo_args_refuses_near_misses(void)
{
  const char *bad[] = {
      "",                // nothing at all (bare "SERVO")
      "0 prox",          // no pulse
      "0 prox ",         // space but no pulse
      "0 PROX 1500",     // joint words are lower case
      "0 elbow 1500",    // not a joint
      "0  prox 1500",    // two spaces
      "0 prox 1500 ",    // trailing space
      "0 prox 1500x",    // junk after the number
      "0 prox -5",       // minus sign: digits only
      "0 prox 70000",    // larger than a uint16_t
      "256 prox 1500",   // larger than a uint8_t
      "x prox 1500",     // arm is not a number
      "0prox 1500",      // no space after the arm
      "0 proxx 1500",    // word too long
  };
  for (const char *line : bad) // try every bad line in turn
  {
    uint8_t arm = 0, joint = 0;
    uint16_t us = 0;
    TEST_ASSERT_FALSE_MESSAGE(parse::servo_args(line, arm, joint, us), line); // the message names the failing line
  }
}

// ---------------------------------------------------------------------------
// read_uint() stops at the first non-digit and leaves the pointer there.
// ---------------------------------------------------------------------------
void test_read_uint_leaves_pointer_after_digits(void)
{
  const char *p = "1500 t"; // digits, then a space
  uint32_t v = 0;
  TEST_ASSERT_TRUE(parse::read_uint(p, 65535, v));
  TEST_ASSERT_EQUAL_UINT32(1500, v);
  TEST_ASSERT_TRUE(*p == ' ');     // pointing at the space after "1500"
}

int main(int, char **)
{
  UNITY_BEGIN();                                     // start counting passes and failures
  RUN_TEST(test_servo_args_reads_good_lines);        // good lines read exactly
  RUN_TEST(test_servo_args_accepts_type_extremes);   // edges of each type
  RUN_TEST(test_servo_args_refuses_near_misses);     // strictness
  RUN_TEST(test_read_uint_leaves_pointer_after_digits); // the helper itself
  return UNITY_END();                                // report, and fail the run if any test failed
}
