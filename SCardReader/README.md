# SCardReader — not part of the POC

A leftover native C++ console project. It was intended as a **PC/SC smartcard
experiment**, but the code is currently just the default "Hello World" stub —
there is no smartcard logic here yet.

It has **no role in the Face Logon POC** and nothing is built on it. It's kept in
the solution only as a placeholder. Safe to ignore; a future cleanup may drop it
(see [STRUCTURE.md](../docs/STRUCTURE.md), "Unused / out of scope").

For the smartcard/CCCD reading that *does* exist, see the enrollment-side
[`VietnamCIDReader`](../VietnamCIDReader/README.md) (C#).

For what the POC actually consists of, start at the
[solution README](../README.md).
