// ===========================================================================
//  parse.h - Step 3.3: read the numbers and words out of a command line
//
//  Pure functions only: they read text and fill in variables, and touch no
//  hardware. That is why they live in a header of their own: the native unit
//  tests can include this file on the PC (test/test_parse), whereas
//  HostLink.cpp, which uses them, needs the real Teensy.
//
//  Parsing is STRICT, like the Python side's re.fullmatch (host/rhi/
//  protocol.py): single spaces, digits only, nothing extra at the end. A line
//  that is nearly right is refused, not half-understood, because a misread
//  pulse width moves a servo somewhere nobody asked for.
// ===========================================================================

#pragma once
// ^ Include this file's contents only once per compiled file.

#include <cstdint>  // uint8_t, uint16_t, uint32_t
#include <cstring>  // strncmp(): compare the first n characters of two strings
#include "config.h" // cfg::PROX and cfg::DIST, the joint indices

namespace parse
{
  // ---------------------------------------------------------------------------
  // read_uint(): read a whole number written in decimal digits at `p`.
  //
  // `p` is passed by reference (`const char*&`), so on success it is left
  // pointing at the first character AFTER the digits, ready for the caller
  // to check what comes next. On failure the result is unusable and the
  // caller gives up on the whole line.
  //
  // Fails if there is no digit at all, or if the number grows past `max`.
  // Checking after every digit means the value can never overflow: it stops
  // at most one digit past `max`.
  //
  // Worked example, p -> "1500 t", max 65535:
  //   '1' -> v = 0 * 10 + 1    =    1
  //   '5' -> v = 1 * 10 + 5    =   15
  //   '0' -> v = 15 * 10 + 0   =  150
  //   '0' -> v = 150 * 10 + 0  = 1500
  //   ' ' is not a digit -> stop. out = 1500, p now points at the ' '.
  // Why `*p - '0'`: characters are stored as numbers, and '0'..'9' are
  // consecutive, so '5' - '0' = 53 - 48 = 5.
  // ---------------------------------------------------------------------------
  inline bool read_uint(const char *&p, uint32_t max, uint32_t &out)
  {
    if (*p < '0' || *p > '9')
    {
      return false; // no digit here: there is no number to read
    }
    uint32_t v = 0; // the value built so far
    while (*p >= '0' && *p <= '9') // for as long as there are digits
    {
      v = v * 10 + static_cast<uint32_t>(*p - '0'); // shift left one decimal place, add this digit
      if (v > max)
      {
        return false; // too big for the caller's type: refuse rather than wrap
      }
      ++p; // move on to the next character
    }
    out = v;     // hand back the finished number
    return true; // success; p now points just past the digits
  }

  // ---------------------------------------------------------------------------
  // servo_args(): read the part of a SERVO line after "SERVO ", which must be
  // exactly  <arm> <joint> <us>  (protocol.h).
  //
  // Returns true and fills arm, joint and us only if the WHOLE text fits.
  // Whether the arm exists (0 or 1) is NOT checked here: that is the
  // ServoDriver's job (servo::is_valid), so the rule lives in one place.
  // The arm is read up to 255 only so that it fits a uint8_t.
  //
  // Worked examples:
  //   "0 prox 1500"   -> true,  arm 0, joint cfg::PROX, us 1500
  //   "1 dist 1450"   -> true,  arm 1, joint cfg::DIST, us 1450
  //   "2 prox 1500"   -> true,  arm 2 (ServoDriver will then refuse it)
  //   "0 prox"        -> false  (no pulse)
  //   "0 PROX 1500"   -> false  (joint words are lower case)
  //   "0 prox 1500 "  -> false  (trailing space: something follows the number)
  //   "0 prox 70000"  -> false  (larger than a uint16_t can hold)
  // ---------------------------------------------------------------------------
  inline bool servo_args(const char *p, uint8_t &arm, uint8_t &joint, uint16_t &us)
  {
    uint32_t a = 0; // the arm number, while it is being read
    if (!read_uint(p, 255, a) || *p != ' ')
    {
      return false; // no arm number, or it is not followed by exactly one space
    }
    ++p; // step over that space

    uint8_t j = 0; // the joint index, once the word is known
    if (strncmp(p, "prox ", 5) == 0)
    {
      j = cfg::PROX; // "prox" and its trailing space
    }
    else if (strncmp(p, "dist ", 5) == 0)
    {
      j = cfg::DIST; // "dist" and its trailing space
    }
    else
    {
      return false; // any other word, or no space after it
    }
    p += 5; // step over the 4-letter word and its space

    uint32_t u = 0; // the pulse width, while it is being read
    if (!read_uint(p, 65535, u) || *p != '\0')
    {
      return false; // no number, too big, or something after it
    }

    arm = static_cast<uint8_t>(a);  // fits: read_uint capped it at 255
    joint = j;                      // PROX or DIST
    us = static_cast<uint16_t>(u);  // fits: read_uint capped it at 65535
    return true;                    // the whole line made sense
  }

} // namespace parse
