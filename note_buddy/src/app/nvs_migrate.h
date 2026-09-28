#pragma once
// One-time NVS namespace rename: the project was called Amar Note, so its
// settings live under the NVS namespace "amar". The rename to Note Buddy moved
// the namespace to "notebuddy"; without a copy every device would come up with
// no Wi-Fi, no cloud keys and no phone bond. Copies keys, then erases the old
// namespace so it cannot come back on a later flash.
int migrateNvsNamespace(const char* fromNs, const char* toNs);
