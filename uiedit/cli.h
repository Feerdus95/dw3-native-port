#pragma once
#include <string>

struct CliResult {
    bool done = false; /* a command line job: no window */
    int code = 0;
    std::string open;  /* --open <theme> */
};
CliResult cli_run(int argc, char **argv);
std::string find_theme_dir(const std::string &name_or_dir);
