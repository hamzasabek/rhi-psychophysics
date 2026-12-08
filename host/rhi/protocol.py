"""The serial message contract, host side. Mirrors firmware/src/protocol.h.

`protocol.h` is the source of truth for what crosses the USB cable. This module
is its Python twin: it knows how to WRITE every command the host sends and how
to READ every reply the Teensy sends. It holds no state and touches no serial
port - it only turns text into data and data into text. That is what makes it
testable with plain string literals and no hardware (see tests/test_protocol.py).

Current grammar (one message per line, plain ASCII, ended by '\n'):

    Host  -> Teensy:   PING <seq>
    Host  -> Teensy:   SERVO <arm> <joint> <us>     (bench command, Step 3.3)
    Teensy -> Host:    PONG <seq> t_us=<n>
    Teensy -> Host:    SENT <arm> <joint> <us> t_us=<n>
    Teensy -> Host:    ERR <msg>

If protocol.h changes, this file and its tests must change in the same commit.
"""

import re  # regular expressions: describe the exact shape a line must have
from dataclasses import dataclass  # concise classes for fixed-shape data

# ---------------------------------------------------------------------------
# Constants shared with the firmware.
# ---------------------------------------------------------------------------

# The Teensy's clock is a 32-bit unsigned counter of microseconds, so t_us
# values live in 0 .. 2**32 - 1 and then wrap back to 0.
#   2**32 us = 4 294 967 296 us = 4294.97 s = 71.6 minutes between wraps.
TEENSY_CLOCK_WRAP_US = 2**32

# HostLink's line buffer holds 128 bytes, one of them reserved for the '\0'
# terminator, so the longest line the firmware accepts is 127 characters.
MAX_LINE_CHARS = 127

# ---------------------------------------------------------------------------
# The shape of a PONG line, written as a regular expression.
#
#   PONG       the literal verb
#   (\d+)      group 1: one or more digits - the echoed sequence number
#    t_us=     a single space, then the literal key
#   (\d+)      group 2: one or more digits - the Teensy clock reading
#
# re.fullmatch (used below) requires the WHOLE line to fit this pattern, so
# "PONG 1 t_us=5 extra" or "PONG 1  t_us=5" (two spaces) are rejected rather
# than half-understood. re.ASCII makes \d mean only 0-9; without it, Python
# would also accept other Unicode digits such as '٣' (Arabic-Indic three).
# ---------------------------------------------------------------------------
_PONG_PATTERN = re.compile(r"PONG (\d+) t_us=(\d+)", re.ASCII)

# The shape of a SENT line, the reply to SERVO (protocol.h):
#
#   SENT          the literal verb
#   (\d+)         group 1: the arm, 0 or 1
#   (prox|dist)   group 2: the joint word, lower case
#   (\d+)         group 3: the pulse REALLY sent, after clamping, in us
#    t_us=(\d+)   group 4: Teensy clock when the pulse reached the PWM hardware
#
# Example: "SENT 0 prox 1830 t_us=48213377" -> ("0", "prox", "1830", "48213377")
_SENT_PATTERN = re.compile(r"SENT (\d+) (prox|dist) (\d+) t_us=(\d+)", re.ASCII)

# The joint words SERVO and SENT use, in one place.
JOINTS = ("prox", "dist")

# A SERVO pulse is a uint16_t in the firmware: 0 .. 65535 us.
MAX_PULSE_US = 65535


class ProtocolError(ValueError):
    """A line arrived that does not follow the contract in protocol.h.

    Subclassing ValueError means code that already catches ValueError
    ("this value is malformed") also catches this, while code that wants to
    be specific can catch ProtocolError alone.
    """


@dataclass(frozen=True)
class Pong:
    """The Teensy's reply to PING.

    frozen=True makes instances read-only after creation: a received message
    is a record of something that happened, and nobody should edit it later.
    """

    seq: int  # the sequence number the host sent, echoed back unchanged
    t_us: int  # Teensy clock (micros()) at the moment it built the reply


@dataclass(frozen=True)
class Err:
    """The Teensy reporting that something went wrong. It keeps running."""

    msg: str  # human-readable description, e.g. "unknown command: PING7"


@dataclass(frozen=True)
class Sent:
    """The Teensy's reply to SERVO: which servo, and the pulse really sent.

    `us` can differ from the pulse requested: the firmware clamps every
    request to that servo's safe range (firmware/src/config.h). Comparing the
    two is how the host notices a clamp.
    """

    arm: int  # 0 = down arm (real hand), 1 = top arm (rubber hand)
    joint: str  # "prox" or "dist"
    us: int  # the pulse width sent, after clamping, in microseconds
    t_us: int  # Teensy clock (micros()) when the pulse reached the PWM hardware


# A received message is exactly one of these. `Pong | Sent | Err` reads as
# "a Pong, a Sent or an Err"; the type checker then insists callers handle all.
Message = Pong | Sent | Err


def format_ping(seq: int) -> str:
    """Build the PING command line for sequence number `seq`.

    The sequence number lets the host match a reply to its request: if a
    stale PONG from an earlier, timed-out ping is still in the pipe, its seq
    will not match and the host can skip it.

    Worked example:
        format_ping(7)  ->  "PING 7\\n"   (6 visible characters + newline)

    Negative numbers are refused because the firmware's reply is parsed with
    \\d+ (digits only), so a "-1" would come back as an unparseable PONG.
    """
    if seq < 0:  # refuse what the reply parser could not read back
        raise ValueError(f"seq must be >= 0, got {seq}")
    return f"PING {seq}\n"  # verb, one space, number, newline - as protocol.h


def format_servo(arm: int, joint: str, us: int) -> str:
    """Build the SERVO bench command: one servo, one pulse width.

    Worked example:
        format_servo(0, "prox", 1500)  ->  "SERVO 0 prox 1500\\n"

    Refused here, because the firmware's strict parser would refuse them too
    (firmware/src/parse.h): a negative arm, a joint other than "prox" or
    "dist", and a pulse outside 0 .. 65535. Whether the arm EXISTS and
    whether the pulse is SAFE are the firmware's decisions: it answers
    "ERR no such servo" or clamps, and the Sent reply shows what happened.
    """
    if arm < 0:  # the firmware reads digits only
        raise ValueError(f"arm must be >= 0, got {arm}")
    if joint not in JOINTS:  # only the two lower-case words
        raise ValueError(f"joint must be one of {JOINTS}, got {joint!r}")
    if not 0 <= us <= MAX_PULSE_US:  # a uint16_t in the firmware
        raise ValueError(f"us must be in 0..{MAX_PULSE_US}, got {us}")
    return f"SERVO {arm} {joint} {us}\n"  # single spaces, as protocol.h


def parse_line(line: str) -> Message:
    """Turn one line received from the Teensy into a Pong, a Sent or an Err.

    Trailing '\\r' and '\\n' are stripped first, so it does not matter whether
    the caller already removed the line ending (Teensy's Serial.println sends
    "\\r\\n").

    Worked example:
        parse_line("PONG 1 t_us=64011034\\r\\n")
          strip line ending  -> "PONG 1 t_us=64011034"
          fullmatch groups   -> ("1", "64011034")
          result             -> Pong(seq=1, t_us=64011034)

        parse_line("ERR unknown command: PING7")
          starts with "ERR " -> Err(msg="unknown command: PING7")

    Anything else raises ProtocolError rather than guessing. Silently
    misreading a line is how a timing bug hides for three months.
    """
    text = line.rstrip("\r\n")  # drop the line ending, whatever form it took

    match = _PONG_PATTERN.fullmatch(text)  # None unless the WHOLE line fits
    if match is not None:  # it is a well-formed PONG
        seq = int(match.group(1))  # "1"        -> 1
        t_us = int(match.group(2))  # "64011034" -> 64011034
        if t_us >= TEENSY_CLOCK_WRAP_US:  # a uint32 can never be this big
            raise ProtocolError(f"t_us out of 32-bit range: {text!r}")
        return Pong(seq=seq, t_us=t_us)

    match = _SENT_PATTERN.fullmatch(text)  # None unless the WHOLE line fits
    if match is not None:  # it is a well-formed SENT
        t_us = int(match.group(4))  # "48213377" -> 48213377
        if t_us >= TEENSY_CLOCK_WRAP_US:  # a uint32 can never be this big
            raise ProtocolError(f"t_us out of 32-bit range: {text!r}")
        return Sent(
            arm=int(match.group(1)),  # "0"    -> 0
            joint=match.group(2),  # "prox" stays "prox"
            us=int(match.group(3)),  # "1830" -> 1830
            t_us=t_us,
        )

    if text.startswith("ERR "):  # "ERR " + message, exactly as HostLink prints
        return Err(msg=text[4:])  # everything after the 4-character "ERR "

    # Neither shape fits. !r shows the text with quotes and escapes, so an
    # empty line or stray whitespace is visible in the error message.
    raise ProtocolError(f"unrecognised line from Teensy: {text!r}")
