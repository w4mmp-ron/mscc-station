# For Stew: split through CAT for WSJT-X (from Ron, 2026-12-04)

Stew,

The client now has VFO B and split (WPF since 11.28.0), and ms-sdr already moves the radio
to the transmit frequency on key-up and back on receive. But the CAT port in ms-sdr, which
WSJT-X and other programs talk to as a Kenwood TS-2000, knows nothing about VFO B. So in
WSJT-X, Split has to be set to None or Fake It. Rig does not work.

What happens today, on all servers as far as I can see (I checked the Pi ms-sdr, comm-port.c):

- When a program asks for VFO B's frequency, ms-sdr sees the question but never answers, so
  the program waits until it gives up.
- When a program sets VFO B's frequency, it is ignored.
- The commands that pick which VFO receives and which transmits are not handled at all.
- The status reply always says VFO A, no split.

What we would like the CAT port to do:

1. Answer the VFO B question with the B frequency.
2. Take a new VFO B frequency from the program and pass it on to the client, so the B
   display moves.
3. Handle "receive on A, transmit on B" from the program, turning split on and off the same
   way the client's SPLIT button does, and tell the client so its button shows it.
4. Report split and the receive / transmit VFO in the status reply.

We have not started this on any server. Ron does not want the Pi version to get ahead of
yours again, so it waits until you have caught up with the earlier Pi changes. Then whoever
gets there first can do it and the other copies it.

Questions:

1. Is the Windows ms-sdr CAT port the same as the Pi one here (no VFO B answer, no split)?
2. Do you want to do it on the Windows and Ubuntu servers yourself, or should we do the Pi
   one first and send you the changes to copy?
3. Avalonia will need to show split when it comes from CAT. Is that fine with you?

73,
Ron
