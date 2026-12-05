#include "../include/SAMPBridge.h"

// Nova now displays /jobskills as a textdraw. Do not send the command or
// infer a snapshot from unrelated UI. Existing saved values remain available;
// absolute levels from each job's normal chat messages are recorded by
// JobParser and JobTracker as they arrive.
void SAMPBridge::UpdateStartupJobSkills(unsigned long /*now*/) {}
