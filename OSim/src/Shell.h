#pragma once

#include "Kernel.h"

#include <string>
#include <vector>

namespace osim {

class Shell {
public:
    explicit Shell(Kernel& kernel) : kernel_(kernel) {}
    void runShell();

private:
    bool executeCommand(const std::string& commandLine);
    std::vector<std::string> splitCommandLine(const std::string& commandLine);
    void printHelp() const;

    Kernel& kernel_;
};

} // namespace osim
