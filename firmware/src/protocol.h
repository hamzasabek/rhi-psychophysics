// ===========================================================================
//  protocol.h - the CONTRACT between the Teensy and the host PC
//
//  This file is the single agreed description of what messages cross the USB
//  cable and what they mean. Both sides must obey it: the C++ firmware here,
//  and the Python host, which mirrors this file in host/rhi/protocol.py.
//  Change one, change the other in the same commit.
//
//  It deliberately contains NO logic - only definitions and documentation.
//  A contract describes; it does not act.
//
//  MESSAGE FORMAT
//  --------------
//  Every message is one line of plain text, ended by a newline '\n'.
//  Plain text (rather than raw bytes) is chosen so a human can read and type
//  the messages directly in a serial monitor while debugging.
//
//  COMMANDS  (host -> Teensy)
//  --------------------------
//    PING <seq>
//        "Are you there?"  <seq> is any number the host chooses; the Teensy
//        will echo it back, so the host can match a reply to its request.
//
//    SERVO <arm> <joint> <us>
//        Bench command (Step 3.3): send one servo a pulse of <us>
//        microseconds, repeated every PWM frame until changed.
//          <arm>   0 = down arm (real hand), 1 = top arm (rubber hand)
//          <joint> prox or dist (lower case)
//          <us>    0 .. 65535; the firmware clamps it to that servo's safe
//                  range in config.h, so no request can pass the limits
//        Example: SERVO 0 prox 1500
//        Single spaces, digits only, nothing after <us>. It talks to the
//        ServoDriver directly, bypassing RobotArm: for bench checks only,
//        never while a trial is running.
//
//  EVENTS / REPLIES  (Teensy -> host)
//  ----------------------------------
//    PONG <seq> t_us=<n>
//        Reply to PING. <seq> is the same number the host sent. <n> is the
//        Teensy's current clock reading in microseconds: a uint32 from
//        micros(), so 0 .. 4294967295, wrapping to 0 every ~71.6 minutes.
//
//    SENT <arm> <joint> <us> t_us=<n>
//        Reply to SERVO. <arm> and <joint> as sent. <us> is the pulse REALLY
//        sent, after clamping: SERVO 0 prox 2000 replies SENT 0 prox 1830
//        (the proximal's level ceiling). <n> is the Teensy clock when the new
//        pulse was handed to the PWM hardware; the servo sees it from the
//        next frame on, up to one frame later (3.0 ms at 333 Hz, 10 ms at
//        100 Hz).
//
//    ERR <msg>
//        Something went wrong (e.g. an unrecognised command). <msg> is a
//        short human-readable description. The Teensy always stays running.
//        For SERVO: "ERR SERVO needs <arm> prox|dist <us>, e.g. SERVO 0 prox
//        1500" for a malformed line, "ERR no such servo: <args>" for an arm
//        other than 0 or 1.
//
//  As the project grows, every new command and reply gets added HERE first,
//  and only then implemented. The contract leads; the code follows.
// ===========================================================================

#pragma once
// ^ include this file's contents only once per compiled file.

// We do not need any definitions here yet - the commands above are simple
// enough to recognise by their text. As the protocol grows we may add
// constants or enums to this file so both sides refer to the same names.
