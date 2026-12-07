// Disk image launcher shown on the bottom screen before DOSBox starts.
#ifndef __CTR_LAUNCHER_H__
#define __CTR_LAUNCHER_H__

#include <string>
#include <vector>

// Lets the user pick a disk or CD image. Returns true and fills cmds with the
// DOSBox commands to run at startup, or returns false to start DOSBox as usual.
bool ctr_launcher(std::vector<std::string>& cmds);

#endif
