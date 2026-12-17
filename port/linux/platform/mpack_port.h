// Mission packs (MPACK//MPACK<n>//... in the user's documents) for the game's code. Defined in osw_linux.cpp.
#pragma once

// The full path of a pack's file, so that opening it does not depend on the working directory, which is the process's
// and which the audio and user-track threads also set. One static buffer: the main thread only.
const char *PortMissionPackPath(int pack, const char *file);

// "[mpack] <message> (cwd <folder>)" in port.log
void PortMissionPackLog(const char *format, ...);
