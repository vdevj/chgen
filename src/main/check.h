#pragma once

#include "config.h"
#include "files.h"
#include "scan.h"

/**
 * Checks a scanned file against chgen's rules, and adds what's wrong to its problems.
 * path is relative to the source folder, as are the paths in sources.
 */
void check_file(scan_result *scan, const char *path, const path_list *sources, const config *c);
