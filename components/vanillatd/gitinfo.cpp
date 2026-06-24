#include "gitinfo.h"

const char GitSHA1[]            = "esp32p4-port";
const char GitShortSHA1[]       = "esp32p4";
const char GitCommitDate[]      = "2026-06-22";
const char GitCommitAuthorName[]= "esp32p4-port";
const char GitTag[]             = "esp32p4";
time_t GitCommitTimeStamp       = 0;
bool GitUncommittedChanges      = false;
bool GitHaveInfo                = false;
int GitRevision                 = 0;
