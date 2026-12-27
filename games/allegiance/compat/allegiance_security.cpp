// Stand-in for the closed AllegianceSecurity.lib. Without Steam's build it has nothing to check: the
// checksum is empty, a player's checksum is never accepted (a server would refuse it), and no artwork
// file has a recorded hash, so files changed by the player still load, as in any open build.
#include "AllegianceSecurity.h"

DrmChecker::DrmChecker() {}
DrmChecker::~DrmChecker() {}
void DrmChecker::GetDrmWrapChecksum(int, char *szOutput, DWORD nOutputLen)
{
    if (szOutput && nOutputLen) szOutput[0] = 0;
}

DrmVerifier::DrmVerifier() {}
DrmVerifier::~DrmVerifier() {}
bool DrmVerifier::CheckDrm(int, char *) { return false; }

FileHashTable::FileHashTable() {}
