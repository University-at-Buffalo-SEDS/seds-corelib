# SEDS CoreLib

Shared, platform-independent firmware code that every SEDS board needs, in one
place: SEDSnet setup and generic call helpers, declaring and handling ABORT and
commands, board identity and status, and the other paths each board repo used
to carry its own copy of (with its own copy of the tests).

Boards pull it in with CMake, the same way as SEDSnet and LaunchCore, and fill
in a small port struct for the hardware-specific parts. Mission rules live here
once, are tested here once, and boards stay thin.

Status: **being set up.** No release yet.

License: GPLv2.
